// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "ardora/applications/observatoryfleet/FleetEnvironment.h"
#include "ardora/applications/observatoryfleet/Mission.h"
#include "ardora/applications/observatoryfleet/Observation.h"
#include "ardora/applications/oceannavigation/Navigation.h"
#include "ardora/physicallayer/wireless/coastal/CoastalChannel.h"
#include "ardora/physicallayer/wireless/coastal/CoastalReceiver.h"
#include "ardora/linklayer/oceanmac/OceanMacTiming.h"
#include <fstream>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <memory>
#include <set>

namespace inet
{
using namespace omnetpp;
using namespace survey;
using navigation::Point;
namespace
{
constexpr int period = 10800, expiry = 21600;
using Action = std::function<void()>;
using Receiver = std::function<void(const Bytes &)>;
struct Alarm : cMessage {
    Action fire;
    Alarm(Action f) : cMessage("local"), fire(std::move(f)) {}
};
struct Datagram : cPacket {
    Bytes payload;
    Receiver accept;
    Datagram(const char *name, const Bytes &data, Receiver f) : cPacket(name), payload(data), accept(std::move(f))
    {
        setByteLength(data.size());
    }
    Datagram *dup() const override { return new Datagram(*this); }
};

struct Site {
    Source clock;
    double initial = 0, energy = 0, last = 0;
    int previous = -period;
    bool hot = false;
    std::map<Identity, Reading> queue;
    int stamp = -1;
    double estimate = 12;
};

struct Vehicle {
    Battery battery;
    Offload offload;
    Point from, to;
    double start = 0, stop = 0;
    int round = -1;
    bool busy = false;
    Point position(double now) const
    {
        return stop <= start ? to : from + (to - from) * std::clamp((now - start) / (stop - start), 0., 1.);
    }
    std::map<Identity, Reading> cargo;
};

struct Task {
    Lease lease;
    std::vector<Bid> bids;
    bool acknowledged = false;
    int visits = 0;
};

struct Bundle {
    Bytes bytes;
    int gateway, attempt = 0;
    double until;
};
} // namespace

class SurveyEndpoint : public cSimpleModule
{
  public:
    void transmit(SurveyEndpoint *dest, double duration, const char *label, const Bytes &bytes, Receiver f)
    {
        Enter_Method_Silent();
        sendDirect(new Datagram(label, bytes, std::move(f)), SimTime(duration), SIMTIME_ZERO, dest->gate("in"));
    }
    void handleMessage(cMessage *msg) override
    {
        std::unique_ptr<Datagram> packet(check_and_cast<Datagram *>(msg));
        packet->accept(packet->payload);
    }
};
Define_Module(SurveyEndpoint);

class CoastalStudy : public cSimpleModule
{
    CoastalChannel channel{"../coastalchannel/channel-v3.txt"};
    CoastalCell cell;
    std::vector<Site> sites;
    std::vector<Vehicle> vehicles;
    std::vector<Berth> docks;
    std::map<int, Task> tasks;
    std::map<int, Bundle> backlog;
    Ledger shore, buoys;
    std::map<Identity, int> generated;
    std::map<std::string, double> stats;
    std::set<Alarm *> pending;
    std::vector<double> lastContact, lastReport, linkReady;
    std::vector<int> lastBid;
    std::vector<bool> live;
    std::set<double> alerts;
    std::ofstream trace, summary;
    int n = 0, v = 0, g = 0, d = 0, horizon = 0, seed = 0, route = 0, serial = 0, roster = 1;
    std::string policy, sampling, scenario, bearer;
    bool fast = false, detail = false;
    double previousMotion = 0;
    double loss = 0, overhead = 0, delay = 0, energy = 1;
    ClockMap clockMap;

    double now() const { return simTime().dbl(); }
    SurveyEndpoint *node(const char *role, int i = -1)
    {
        return check_and_cast<SurveyEndpoint *>(getParentModule()->getSubmodule(role, i));
    }
    void at(double t, Action f, int priority = 0)
    {
        if (SimTime(t) >= SimTime(horizon))
            return;
        auto a = new Alarm(std::move(f));
        pending.insert(a);
        a->setSchedulingPriority(priority);
        scheduleAt(SimTime(t), a);
    }
    void handleMessage(cMessage *msg) override
    {
        auto a = check_and_cast<Alarm *>(msg);
        pending.erase(a);
        std::unique_ptr<Alarm> owner(a);
        a->fire();
    }
    void delivered(const Receiver &f, const Bytes &bytes, bool erased)
    {
        Enter_Method_Silent();
        stats[erased ? "lost" : "received"]++;
        if (!erased)
            f(bytes);
    }
    void sendFrame(SurveyEndpoint *source, SurveyEndpoint *dest, double seconds, const char *label, const Bytes &bytes,
                   Receiver f, bool erased = false)
    {
        stats["sent"]++;
        stats["bytes"] += bytes.size();
        stats[std::string("tx.") + label]++;
        if (detail)
            trace << now() << ",tx." << label << "," << source->getId() << "," << dest->getId() << "," << bytes.size()
                  << "," << seconds << "," << erased << "\n";
        source->transmit(dest, seconds, label, bytes,
                         [this, f, erased](const Bytes &data) { delivered(f, data, erased); });
    }
    void log(const char *event, int id, int task, double a = 0, double b = 0, double c = 0)
    {
        if (detail)
            trace << now() << "," << event << "," << id << "," << task << "," << a << "," << b << "," << c << "\n";
    }
    Point target(int sector) const
    {
        return {-140. + 360. * sector / (v - 1), -520. - route * 55. - 45. * (sector % 4), 7};
    }
    Point station(int k) const { return {-140. + 360. * k / (d - 1), 0, 5}; }
    Point instrument(int i) const
    {
        auto p = target(i % v);
        return p + Point{double(i / v % 8) * 5 - 17.5, double(i / v / 8) * 5 - 17.5, 3};
    }
    navigation::Navigator locate(int j)
    {
        Point actual = vehicles[j].position(now());
        std::vector<navigation::Range> ranges;
        int k = 0;
        for (Point anchor : std::vector<Point>{{-160, 80, 2}, {260, 80, 2}, {80, -950, 2}}) {
            double noise = .006 * (2 * fleet::draw(seed, 30 + k++, j, int(now())) - 1);
            ranges.push_back({anchor, distance(anchor, actual) + noise, .006});
        }
        navigation::Navigator nav;
        double pressure = actual.z + .01 * (2 * fleet::draw(seed, 34, j, int(now())) - 1);
        auto fix = navigation::solve(ranges, pressure, .01);
        if (!nav.correct(now(), now(), 1, fix))
            throw cRuntimeError("Invalid coastal fix");
        return nav;
    }
    bool faults() const { return scenario == "faults" || scenario == "blackout"; }
    bool offline(int j) const
    {
        int cycle = int(now()) / period;
        return faults() && j == (seed % v) && (cycle % 40 >= 2 && cycle % 40 < 5);
    }
    // Between two consecutive velocity changes all relative tracks are
    // linear. Minimize squared separation over that entire interval.
    void separation(double t)
    {
        if (t <= previousMotion)
            return;
        for (int j = 0; j < v; j++)
            for (int k = 0; k < j; k++) {
                Point r = vehicles[j].position(previousMotion) - vehicles[k].position(previousMotion);
                Point dr = vehicles[j].position(t) - vehicles[k].position(t) - r;
                double dot = r.x * dr.x + r.y * dr.y + r.z * dr.z;
                double f = norm(dr) > 0 ? std::clamp(-dot / (norm(dr) * norm(dr)), 0., 1.) : 0.;
                stats["separation"] = std::min(stats["separation"], norm(r + dr * f));
            }
        previousMotion = t;
    }
    void move(int j, Point end, double duration)
    {
        separation(now());
        auto &a = vehicles[j];
        a.battery.advance(now());
        a.from = a.position(now());
        a.to = end;
        a.start = now();
        a.stop = now() + duration;
        channel.validateRoute(a.from.x, a.from.y, a.from.z, end.x, end.y, end.z);
        a.battery.moving = true;
        stats["travel"] += distance(a.from, end);
        log("route", j, a.round, end.x, end.y, a.stop);
    }
    void stop(int j)
    {
        separation(now());
        auto &b = vehicles[j].battery;
        b.advance(now());
        b.moving = false;
        if (b.joules < 12000)
            stats["reserveViolations"]++;
    }
    int truth(int i, int t) const
    {
        int since = t - fleet::eventStart(seed, t / fleet::DAY) - (i % v) * 90;
        return scenario != "quiet" && since >= 0 && since < 3600 ? 16000 : 12000;
    }
    void sample(int t)
    {
        for (int i = 0; i < n; i++) {
            auto &s = sites[i];
            if (s.energy <= 0)
                continue;
            bool monitor = sampling != "periodic";
            bool conserve = sampling == "energy" && s.energy < s.initial * .35;
            if (monitor || t - s.previous >= period) {
                if (!debit(s, t, .0048))
                    continue;
                int value = truth(i, t) + int(500 * fleet::draw(seed, 2, i, t)) - 250;
                if (value > 14500)
                    s.hot = true;
                if (value < 13500)
                    s.hot = false;
                if (t - s.previous >= period || (monitor && s.hot && t - s.previous >= (conserve ? 3600 : 1200))) {
                    auto r = s.clock.acquire(i + 1, uint64_t(t) * 1000000000, value);
                    generated.emplace(r.key(), t);
                    s.queue.emplace(r.key(), r);
                    s.previous = t;
                    log("offer", i, r.sequence, value, s.energy);
                }
            }
        }
        at(t + 1200, [=] { sample(t + 1200); });
    }
    bool debit(Site &s, double t, double impulse)
    {
        constexpr double sleep = .000036;
        if (!s.energy)
            return false;
        double emptyAt = s.last + s.energy / sleep;
        double needed = (t - s.last) * sleep + impulse;
        bool enough = s.energy >= needed;
        s.energy = std::max(0., s.energy - needed);
        s.last = t;
        if (!s.energy && (!stats.count("firstEmpty") || std::min(t, emptyAt) < stats["firstEmpty"]))
            stats["firstEmpty"] = std::min(t, emptyAt);
        return enough;
    }
    void account(int t)
    {
        for (auto &s : sites)
            debit(s, t, 0);
    }
    void score(int t)
    {
        for (int i = 0; i < n; i++) {
            auto &s = sites[i];
            double error = s.estimate - truth(i, t) * .001;
            stats["cells"]++;
            stats["square"] += error * error;
            if (s.stamp >= 0) {
                stats["observed"]++;
                stats["observedSquare"] += error * error;
                if (t - s.stamp <= 14400)
                    stats["fresh"]++;
            }
        }
        at(t + 1200, [=] { score(t + 1200); }, 5);
    }
    void shoreReceive(const Bytes &data)
    {
        int id = get(data, 0), attempt = get(data, 4), k = get(data, 8);
        for (auto &r : unpack(Bytes(data.begin() + 12, data.end()))) {
            if (now() >= r.stampNs * 1e-9 + expiry)
                continue;
            auto receipt = shore.receive(r.encode());
            if (receipt == Receipt::Conflict)
                throw cRuntimeError("Shore identity conflict");
            if (receipt == Receipt::Duplicate) {
                stats["duplicates"]++;
                continue;
            }
            auto stamp = clockMap.convert(r, simTime().inUnit(SIMTIME_NS), 1000000);
            auto &s = sites.at(r.source - 1);
            log("shore", r.source - 1, r.sequence, r.milliC, id, attempt);
            if (stamp < 0 || stamp / 1000000000 <= s.stamp)
                continue;
            s.stamp = stamp / 1000000000;
            s.estimate = r.milliC * .001;
            if (s.estimate >= 14.5 && now() - s.stamp <= 14400 &&
                (alerts.empty() || now() - *alerts.rbegin() >= 7200)) {
                alerts.insert(now());
                log("warning", r.source - 1, r.sequence, s.stamp, s.estimate);
            }
        }
        sendFrame(node("shore"), node("gateway", k), .1, "receipt", Bytes(data.begin(), data.begin() + 12),
                  [this](const Bytes &ack) {
                      auto it = backlog.find(get(ack, 0));
                      if (it != backlog.end() && unsigned(it->second.attempt) == get(ack, 4))
                          backlog.erase(it);
                      else
                          stats["staleAck"]++;
                  });
    }
    // Encode an acknowledged short data message per application fragment.
    // The slot and outage model below owns timing, the native VDE codec
    // owns block capacity, padding, checksum and corruption rejection.
    void terrestrial(int k, int id, int attempt, const Bytes &data, bool lost)
    {
        using namespace vdes::ter;
        constexpr size_t capacity = 204;
        size_t count = (data.size() + capacity - 1) / capacity;
        auto assembly =
            std::make_shared<Assembly>(Assembly{{{uint32_t(k + 1), 1, uint32_t(id)}, uint64_t(attempt)}, count, {}});
        double elapsed = .25;
        for (size_t i = 0; i < count; i++) {
            Bytes part;
            put(part, id);
            put(part, attempt);
            put(part, i, 1);
            put(part, count, 1);
            part.insert(part.end(), data.begin() + i * capacity,
                        data.begin() + std::min(data.size(), (i + 1) * capacity));
            auto msg = makeShared<VdeTerShortData>();
            msg->setMessageType(92);
            msg->setSourceId(k + 1);
            msg->setDestinationId(999);
            msg->setPayloadArraySize(part.size());
            for (size_t j = 0; j < part.size(); j++)
                msg->setPayload(j, part[j]);
            msg->setChunkLength(B(13 + part.size()));
            auto encoded = encodeVdeTerFrame(17, msg);
            const auto &frame = encoded->getBytes();
            if (frame.size() != 235)
                throw cRuntimeError("Unexpected VDE frame length");
            elapsed = .25 + i * (60. / 2250) + physicallayer::getVdesPhyMode(17).getDuration().dbl();
            sendFrame(
                node("gateway", k), node("shore"), elapsed, "vde", frame,
                [this, assembly](const Bytes &bytes) {
                    Packet packet("vde", makeShared<BytesChunk>(bytes));
                    auto decoded = dynamicPtrCast<const VdeTerShortData>(decodeVdeTerFrame(packet));
                    if (!decoded || decoded->getDestinationId() != 999)
                        throw cRuntimeError("Invalid VDE frame");
                    Bytes payload;
                    for (size_t j = 0; j < decoded->getPayloadArraySize(); j++)
                        payload.push_back(decoded->getPayload(j));
                    if (payload.size() <= 10 || payload[9] != assembly->size)
                        throw cRuntimeError("Invalid VDE count");
                    Transaction tx{{decoded->getSourceId(), 1, uint32_t(get(payload, 0))}, get(payload, 4)};
                    auto result = assembly->add(tx, payload[8], Bytes(payload.begin() + 10, payload.end()));
                    if (!result.empty()) {
                        stats["reassembled"]++;
                        shoreReceive(result);
                    }
                },
                lost);
        }
    }
    void forward(int id)
    {
        if (!backlog.count(id))
            return;
        auto &b = backlog.at(id);
        if (now() >= b.until) {
            backlog.erase(id);
            stats["queueExpiry"]++;
            return;
        }
        int k = b.gateway;
        if (linkReady[k] > now() + 1e-8) {
            at(linkReady[k], [=] { forward(id); });
            return;
        }
        Bytes data;
        put(data, id);
        put(data, ++b.attempt);
        put(data, k);
        data.insert(data.end(), b.bytes.begin(), b.bytes.end());
        std::string path = bearer;
        if (path == "auto")
            path = std::vector<std::string>{"cell", "vde", "sat"}[(b.attempt - 1) % 3];
        bool outage =
            scenario == "blackout" || (faults() && int(now()) % fleet::DAY >= 43200 && int(now()) % fleet::DAY < 49200);
        const CellularService &service = cell;
        double duration = path == "cell"  ? service.seconds(data.size())
                          : path == "vde" ? .25 + (60. / 2250) * ((data.size() + 203) / 204)
                                          : .3 + 8. * data.size() / 64000;
        if (path == "cell" && scenario == "handover" && !std::isfinite(cell.loss)) {
            cell.loss = now() + duration / 2;
            cell.restored = now() + 300;
        }
        bool lost = outage || (path == "cell" && !service.covered(now(), now() + duration)) ||
                    (faults() && path != "sat" && int(now() / period) % 5 == 1);
        linkReady[k] = now() + duration;
        stats["gatewayJ"] += duration * 4;
        log("backhaul", id, b.attempt, k, duration, lost);
        if (path == "vde")
            terrestrial(k, id, b.attempt, data, lost);
        else
            sendFrame(
                node("gateway", k), node(path == "sat" ? "satellite" : "shore"), duration, path.c_str(), data,
                [this, path](const Bytes &bytes) {
                    if (path != "sat")
                        shoreReceive(bytes);
                    else
                        sendFrame(node("satellite"), node("ground"), .28 + 8. * bytes.size() / 64000, "downlink", bytes,
                                  [this](const Bytes &relay) {
                                      sendFrame(node("ground"), node("shore"), .01 + 8. * relay.size() / 1e7, "wired",
                                                relay, [this](const Bytes &frame) { shoreReceive(frame); });
                                  });
                },
                lost);
        at(now() + (b.attempt % 3 == 0 ? 600 : 2), [=] { forward(id); });
    }
    void offload(int j, int k, int task, int attempt = 1)
    {
        auto &a = vehicles[j];
        std::vector<Reading> records;
        for (auto it = a.cargo.begin(); it != a.cargo.end() && records.size() < 16;) {
            if (now() >= it->second.stampNs * 1e-9 + expiry)
                it = a.cargo.erase(it);
            else
                records.push_back((it++)->second);
        }
        if (records.empty())
            return;
        bool align = task % 3 == 0, clear = task % 3 != 1;
        double range = distance(a.position(now()), gateway(k));
        auto link = select(range, align && attempt == 1, clear);
        const char *name = link == Link::Optical ? "optical" : link == Link::Induction ? "induction" : "acoustic";
        Bytes data = batch(records);
        auto token = a.offload.start(data);
        double cost = 8. * data.size() / (link == Link::Optical ? 1e6 : link == Link::Induction ? 64000 : 8000);
        bool departed = scenario == "departure" && attempt == 1;
        a.battery.spend(cost * .5);
        sendFrame(
            node("auv", j), node("gateway", k), cost + range / 1500, name, data,
            [=](const Bytes &bytes) {
                std::vector<Reading> fresh;
                double until = 0;
                for (auto &r : unpack(bytes)) {
                    auto status = buoys.receive(r.encode());
                    if (status == Receipt::Conflict)
                        throw cRuntimeError("Gateway conflict");
                    if (status == Receipt::New) {
                        fresh.push_back(r);
                        until = std::max(until, expiry + r.stampNs * 1e-9);
                        log("gateway", r.source - 1, r.sequence, serial + 1, k);
                    }
                }
                if (!fresh.empty()) {
                    backlog.emplace(++serial, Bundle{batch(fresh), k, 0, until});
                    forward(serial);
                }
                sendFrame(node("gateway", k), node("auv", j), .02, "offloadAck", token, [=](const Bytes &reply) {
                    auto confirmed = vehicles[j].offload.confirm(reply);
                    if (confirmed.empty())
                        return;
                    for (auto &r : unpack(confirmed))
                        vehicles[j].cargo.erase(r.key());
                    offload(j, k, task);
                });
            },
            departed);
        if (departed)
            at(now() + cost + .2, [=] { offload(j, k, task, 2); });
    }
    void poll(int i, int j, int task, int retry = 0)
    {
        auto &s = sites[i];
        std::vector<Reading> records;
        for (auto it = s.queue.begin(); it != s.queue.end() && records.size() < 16;) {
            if (now() >= it->second.stampNs * 1e-9 + expiry)
                it = s.queue.erase(it);
            else
                records.push_back((it++)->second);
        }
        if (records.empty() || s.energy <= 0)
            return;
        Bytes bytes;
        put(bytes, i);
        put(bytes, task);
        put(bytes, retry);
        Bytes body = batch(records);
        bytes.insert(bytes.end(), body.begin(), body.end());
        double air = bytes.size() * .001;
        double pathDelay = delay, per = loss;
        if (!fast) {
            auto p = instrument(i), q = vehicles[j].position(now());
            auto link = channel.lookup(p.x, p.y, p.z, q.x, q.y, q.z, now());
            pathDelay = link.delay;
            per =
                link.blocked ? 1 : CoastalReceiver::errorRate(2e-9 * link.gain / link.noiseWatts, bytes.size(), false);
            per = 1 - (1 - per) * .97;
        }
        double tx = air * .5 * (fast ? energy : 1);
        if (!debit(s, now(), tx))
            return;
        stats["service"] += air;
        stats["recordSlots"] += records.size();
        vehicles[j].battery.spend(air * .2);
        stats["air"] += air;
        stats["propagation"] += pathDelay;
        stats["txJ"] += tx;
        stats["attempts"]++;
        stats["retries"] += retry;
        stats["slack"] += 1.6 - air - pathDelay;
        bool lost = fleet::draw(seed, 10 + retry, i, task) < per;
        stats["erasures"] += lost;
        log("poll", i, task, j, records.front().sequence, lost);
        auto receive = [=](const Bytes &data) {
            auto list = unpack(Bytes(data.begin() + 12, data.end()));
            vehicles[j].battery.spend(.012 * .5);

            for (auto &r : list) {
                vehicles[j].cargo.emplace(r.key(), r);
                log("carry", i, r.sequence, j, task);
            }
            sendFrame(node("auv", j), node("site", i), .012 + pathDelay, "sampleAck",
                      Bytes(data.begin(), data.begin() + 12), [=](const Bytes &ack) {
                          if (debit(sites[i], now(), .012 * .2) && get(ack, 4) == unsigned(task) &&
                              get(ack, 8) == unsigned(retry))
                              for (auto &r : list)
                                  sites[i].queue.erase(r.key());
                      });
        };
        if (fast) {
            if (!lost)
                at(now() + air + pathDelay + overhead, [=] { receive(bytes); });
        } else
            sendFrame(node("site", i), node("auv", j), air + pathDelay, "sample", bytes, receive, lost);
        if (!retry)
            at(now() + .8, [=] {
                if (sites[i].queue.count(records.front().key()))
                    poll(i, j, task, 1);
            });
    }
    void control(SurveyEndpoint *a, SurveyEndpoint *b, const char *label, int id, int value, int token, Action f,
                 bool drop = false)
    {
        Bytes bytes;
        put(bytes, id);
        put(bytes, value);
        put(bytes, token);
        stats["control"] += bytes.size();
        if (std::string(a->getName()) == "auv")
            vehicles.at(a->getIndex()).battery.spend(bytes.size() * .0005);
        if (std::string(b->getName()) == "auv")
            vehicles.at(b->getIndex()).battery.spend(bytes.size() * .0002);
        sendFrame(
            a, b, .12, label, bytes,
            [bytes, f](const Bytes &data) {
                if (data == bytes)
                    f();
            },
            drop);
    }
    Point gateway(int k) const { return {-140. + 360. * k / (g - 1), 20, 5}; }
    Point rendezvous(int j, int id) const
    {
        // Close approach at the inductive coupler, otherwise use the
        // assigned stand-off lane. Obstruction is a separate test input.
        return gateway(id % g) + Point{id % 3 == 1 ? .2 * (j + 1) : 5. + 2. * j, -.5, 0};
    }
    Point waiting(int j, int k) const { return station(k) + Point{double(j) * 3, 20, 0}; }
    void sense(int k)
    {
        bool occupied = false;
        for (auto &vehicle : vehicles)
            if (distance(vehicle.position(now()), station(k)) < 1)
                occupied = true;
        docks[k].observe(occupied ? Occupancy::Occupied : Occupancy::Clear, now());
        log("occupancy", k, docks[k].generation, occupied, docks[k].powered);
    }
    void leave(int j, int k, int token)
    {
        separation(now());
        auto &a = vehicles[j];
        a.battery.advance(now());
        a.battery.charging = false;
        docks[k].powered = false;
        log("disconnect", j, k, a.battery.joules, token);
        move(j, waiting(j, k), 30);
        at(now() + 30, [=] {
            stop(j);
            sense(k);
            vehicles[j].busy = false;
            control(
                node("auv", j), node("dock", k), "release", j, k, token, [=] { docks[k].release(j, token); },
                scenario == "stall" && token == 1);
        });
    }
    void request(int j, int k, int tries = 0)
    {
        if (tries >= 40) {
            stats["aborts"]++;
            log("abort", j, k);
            vehicles[j].busy = false;
            return;
        }
        control(node("auv", j), node("dock", k), "request", j, k, tries, [=] {
            auto &dock = docks[k];
            sense(k);
            dock.healthy = !(faults() && k == 0 && int(now() / period) % 40 == 3);
            if (scenario == "blocked" && k == 0 && now() < 1600)
                dock.observe(Occupancy::Unknown, now());
            int token = dock.request(j, now(), now() + 750);
            int wait = std::max(0., dock.end - now());
            control(node("dock", k), node("gateway", 0), "berth", k, token, wait,
                    [=] { lastContact[k] = now() + wait; });
            control(node("dock", k), node("auv", j), token ? "grant" : "wait", j, k, token, [=] {
                if (!token || !docks[k].valid(j, token, now())) {
                    stats["waits"]++;
                    at(now() + 90, [=] { request(j, k, tries + 1); });
                    return;
                }
                move(j, station(k), 30);
                at(now() + 30, [=] {
                    stop(j);
                    sense(k);
                    auto nav = locate(j);
                    bool aligned = nav.clearance(now(), station(k), 1, .1) == "clear" && scenario != "navLoss";
                    log("alignment", j, k, norm(nav.sigma()), distance(nav.position(), station(k)), aligned);
                    control(node("auv", j), node("dock", k), "contact", j, k, token, [=] {
                        if (!docks[k].confirm(j, token, now(), aligned)) {
                            stats["refused"]++;
                            leave(j, k, token);
                            return;
                        }
                        auto &battery = vehicles[j].battery;
                        battery.advance(now());
                        battery.charging = true;
                        stats["charges"]++;
                        stats["dock." + std::to_string(k)]++;
                        log("charge", j, k, battery.joules, token);
                        if (scenario == "stall" && k == 0 && token == 1) {
                            at(docks[k].end, [=] {
                                sense(k);
                                auto &b = vehicles[j].battery;
                                b.advance(now());
                                b.charging = false;
                                log("expiredOccupied", j, k, b.joules, token);
                                at(now() + 400, [=] { leave(j, k, token); });
                            });
                        } else
                            at(now() + (scenario == "interrupt" ? 20 : 610), [=] { leave(j, k, token); });
                    });
                });
            });
        });
    }
    void collect(int j, int id, int token)
    {
        auto &a = vehicles[j];
        a.busy = true;
        a.round = id / v;
        auto p = target(id % v);
        double trip = distance(locate(j).position(), p) / 1.5;
        move(j, p, trip);
        at(now() + trip, [=] {
            stop(j);
            if (tasks[id].visits++)
                stats["redundant"]++;
            int slot = 0;
            for (int i = id % v; i < n; i += v, slot++)
                at(now() + slot * 1.6, [=] { poll(i, j, id); });
            at(now() + slot * 1.6 + 1, [=] {
                int k = (id % v) % d;
                auto dest = rendezvous(j, id);
                double duration = distance(locate(j).position(), dest) / 1.5;
                move(j, dest, duration);
                at(now() + duration, [=] {
                    stop(j);
                    stats["returns"]++;
                    int gw = id % g;
                    stats["gateway." + std::to_string(gw)]++;
                    offload(j, gw, id);
                    control(node("auv", j), node("gateway", 0), "complete", j, id, token, [=] {
                        if (tasks[id].lease.complete(j, token, now())) {
                            stats["done"]++;
                            lastReport[id % v] = now();
                        } else
                            stats["stale"]++;
                    });
                    at(now() + 45, [=] {
                        move(j, waiting(j, k), 30);
                        at(now() + 30, [=] {
                            stop(j);
                            request(j, k);
                        });
                    });
                });
            });
        });
    }
    void assign(int round, bool recovery)
    {
        std::set<int> selected;
        for (int j = 0; j < v; j++) {
            bool online = lastBid[j] == round;
            if (online != live[j]) {
                roster++;
                live[j] = online;
                stats["rosterChanges"]++;
            }
        }
        for (int sector = 0; sector < v; sector++) {
            int id = round * v + sector;
            auto &t = tasks[id];
            if (t.lease.done || now() < t.lease.end)
                continue;
            std::sort(t.bids.begin(), t.bids.end(), [this, sector](const Bid &a, const Bid &b) {
                if (policy == "auction")
                    return a.order() < b.order();
                return (a.vehicle + v - sector) % v < (b.vehicle + v - sector) % v;
            });
            for (auto &bid : t.bids) {
                int j = bid.vehicle;
                if (selected.count(j) || !std::isfinite(bid.cost()) || (policy == "fixed" && j != sector)) {
                    log("decline", j, id, bid.cost(), roster);
                    continue;
                }
                if (!t.lease.award(j, now(), now() + 4000))
                    break;
                selected.insert(j);
                int token = t.lease.epoch;
                log("award", j, id, bid.cost(), token, roster);
                stats["assigned"]++;
                stats["reassigned"] += recovery;
                bool drop = faults() && round % 8 == 1 && sector == 0 && !recovery;
                control(
                    node("gateway", 0), node("auv", j), "lease", j, id, token,
                    [=] {
                        if (vehicles[j].busy || !tasks[id].lease.valid(j, token, now()))
                            return;
                        control(node("auv", j), node("gateway", 0), "accept", j, id, token,
                                [=] { tasks[id].acknowledged = true; });
                        collect(j, id, token);
                    },
                    drop);
                break;
            }
        }
    }
    void dispatch(int round, bool recovery = false)
    {
        for (int k = 0; k < v; k++)
            tasks[round * v + k].bids.clear();
        for (int j = 0; j < v; j++) {
            auto &a = vehicles[j];
            if (offline(j) || a.busy) {
                log("unavailable", j, round);
                continue;
            }
            a.battery.advance(now());
            for (int k = 0; k < v; k++) {
                int id = round * v + k;
                if (tasks[id].lease.done)
                    continue;
                Bytes call;
                put(call, id);
                put(call, roster);
                put(call, int(now() - lastReport[k]));
                put(call, std::max(0., lastContact[k % d] - now()));
                stats["control"] += call.size();
                vehicles[j].battery.spend(call.size() * .0002);
                sendFrame(node("gateway", 0), node("auv", j), .12, "call", call, [=](const Bytes &request) {
                    if (get(request, 0) != unsigned(id) || get(request, 4) != unsigned(roster))
                        return;
                    auto nav = locate(j);
                    double trip = (distance(nav.position(), target(k)) + distance(target(k), rendezvous(j, id))) / 1.5;
                    double reserve = vehicles[j].battery.joules - 41 * trip;
                    if (reserve < 24000) {
                        log("reserve", j, id, reserve);
                        return;
                    }
                    double age = get(request, 8), error = norm(nav.sigma());
                    Bytes bytes;
                    for (double field :
                         {double(j), double(id), age, trip, reserve, 4000 - trip, error, double(get(request, 12))})
                        put(bytes, std::llround(field * 1000));
                    // One reserved window per bidder and task in the common group.
                    auto slot = oceanmac::firstAdmissible((j * v + k) * 200, 32, {0, 15000}, 100, {});
                    if (!slot)
                        throw cRuntimeError("Bid window exhausted");
                    at(now() + *slot * .001, [=] {
                        stats["control"] += bytes.size();
                        vehicles[j].battery.spend(bytes.size() * .0005);
                        sendFrame(node("auv", j), node("gateway", 0), .132, "bid", bytes, [=](const Bytes &data) {
                            auto field = [&](int i) { return get(data, 4 * i) * .001; };
                            Bid b{int(field(0)), field(2), field(3), field(4), field(5), field(6), field(7)};
                            tasks.at(int(field(1))).bids.push_back(b);
                            lastBid[b.vehicle] = round;
                            log("bid", j, id, b.age, b.travel, b.reserve);
                            log("window", j, id, b.window, b.error, b.berthWait);
                        });
                    });
                });
            }
        }
        at(now() + 16, [=] { assign(round, recovery); });
        if (!recovery) {
            if (policy != "fixed")
                at(now() + 4800, [=] { dispatch(round, true); });
            at(now() + period, [=] { dispatch(round + 1); });
        }
    }
    void gauge(int t)
    {
        Bytes data;
        put(data, t);
        put(data, channel.levelMillimetres(t));
        sendFrame(
            node("gateway", 0), node("shore"), .1, "gauge", data,
            [this](const Bytes &bytes) {
                stats["gauge"]++;
                log("level", 0, get(bytes, 0), get(bytes, 4));
            },
            scenario == "blackout");
        at(t + fleet::DAY, [=] { gauge(t + fleet::DAY); });
    }
    void monitor(int t)
    {
        account(t);

        at(t + 60, [=] { monitor(t + 60); }, -1);
    }
    void initialize() override
    {
        auto parent = getParentModule();
        n = parent->par("sites");
        v = parent->par("vehicles");
        g = parent->par("gateways");
        d = parent->par("docks");
        horizon = par("hours").intValue() * 3600;
        seed = par("trial");
        route = par("route");
        if (seed < 0 || n > 64 * v || v < 2 || v > 8 || n < v || n > 512 || g < 2 || d < 2 || d > v || g > v ||
            horizon <= 0 || horizon > 2592000 || route < 0 || route > 4)
            throw cRuntimeError("Invalid coastal deployment");
        policy = par("policy").stdstringValue();
        sampling = par("sampling").stdstringValue();
        scenario = par("scenario").stdstringValue();
        bearer = par("bearer").stdstringValue();
        if (!std::set<std::string>{"auction", "fixed", "central"}.count(policy) ||
            !std::set<std::string>{"periodic", "threshold", "energy"}.count(sampling) ||
            !std::set<std::string>{"auto", "vde", "cell", "sat"}.count(bearer) ||
            !std::set<std::string>{"nominal", "quiet", "blackout", "handover", "departure", "interrupt", "stall",
                                   "blocked", "navLoss", "faults"}
                 .count(scenario))
            throw cRuntimeError("Unknown coastal study setting");
        detail = par("detailed");
        fast = par("fast");
        loss = par("loss");
        overhead = par("overhead");
        delay = par("delay");
        energy = par("energy");
        if (fast && (loss < 0 || loss > 1 || delay <= 0 || overhead < 0 || energy <= 0))
            throw cRuntimeError("Invalid fitted service");
        auto path = par("outputPath").stdstringValue();
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        summary.open(path + ".csv");
        summary << std::setprecision(16);
        if (detail) {
            trace.open(path + ".events.csv");
            trace << "seconds,event,source,target,a,b,c\n" << std::setprecision(13);
        }
        if (!summary || (detail && !trace))
            throw cRuntimeError("Cannot create study output");
        sites.resize(n);
        vehicles.resize(v);
        docks.resize(d);
        linkReady.resize(g);
        lastBid.assign(v, -1);
        live.assign(v, true);
        lastContact.resize(d);
        lastReport.resize(v);
        stats["separation"] = 1e6;
        for (int j = 0; j < v; j++)
            vehicles[j].to = waiting(j, j % d);
        clockMap.entries[{1, 1}] = {0, 0, UINT64_MAX};
        for (int i = 0; i < n; i++) {
            node("site", i);
            auto p = instrument(i);
            sites[i].energy = sites[i].initial = 92 + 22 * fleet::draw(seed, 3, i, 0);
            log("site", i, i % v, p.x, p.y, sites[i].energy);
        }
        at(0, [this] { monitor(0); }, -1);
        at(0, [this] { sample(0); });
        at(60, [this] { dispatch(0); });
        at(600, [this] { score(600); }, 5);
        at(43200, [this] { gauge(43200); });
    }
    void finish() override
    {
        // The catalogue can explicitly stop after one second to check
        // initialization. Never publish partial observations as a study.
        if (simTime() < SimTime(horizon)) {
            recordScalar("incomplete", 1);
            return;
        }
        if (simTime() != SimTime(horizon))
            throw cRuntimeError("Study ran past its configured horizon");
        account(horizon);
        separation(horizon);
        for (auto &a : vehicles) {
            auto &b = a.battery;
            b.advance(horizon);
            if (!b.balanced())
                throw cRuntimeError("Battery imbalance");
            stats["vehicleJ"] += b.load;
            stats["acceptedJ"] += b.accepted;
            stats["conversionJ"] += b.conversion;
            stats["rejectedJ"] += b.rejected;
            stats["inputJ"] += b.input;
            stats["remainingJ"] += b.joules;
        }
        for (auto &s : sites) {
            stats["sensorJ"] += s.initial - s.energy;
            stats["empty"] += s.energy == 0;
            stats["active"] += s.clock.sequence > 0;
        }
        for (auto &[key, t] : generated) {
            if (shore.accepted.count(key))
                stats["delivered"]++;
            else
                stats[t + expiry <= horizon ? "expired" : "pending"]++;
        }
        stats["offered"] = generated.size();
        for (auto &a : vehicles)
            stats["cargoCopies"] += a.cargo.size();
        for (auto &site : sites)
            stats["siteCopies"] += site.queue.size();
        for (auto &entry : backlog)
            stats["gatewayCopies"] += unpack(entry.second.bytes).size();
        for (auto &[id, t] : tasks) {
            stats["acceptedTasks"] += t.acknowledged;
            stats["unvisited"] += !t.visits;
        }
        stats["tasks"] = tasks.size();
        stats["missed"] = tasks.size() - stats["done"];
        stats["shoreJ"] = horizon * 2 + stats["tx.receipt"] * .1;
        stats["gatewayJ"] += g * horizon;
        stats["inflight"] = stats["sent"] - stats["received"] - stats["lost"];
        stats["events"] = getSimulation()->getEventNumber();
        auto remaining = alerts;
        if (scenario != "quiet")
            for (int day = 0; day * fleet::DAY < horizon; day++) {
                int onset = fleet::eventStart(seed, day);
                if (onset >= horizon)
                    continue;
                stats["episodes"]++;
                auto it = remaining.lower_bound(onset);
                if (it != remaining.end() && *it < onset + 14400) {
                    stats["hits"]++;
                    stats["latency"] += *it - onset;
                    remaining.erase(it);
                }
            }
        stats["false"] = remaining.size();
        for (auto &[key, value] : stats)
            summary << key << "," << value << "\n";
        summary.flush();
        if (detail)
            trace.flush();
    }

  public:
    ~CoastalStudy() override
    {
        for (auto a : pending)
            cancelAndDelete(a);
    }
};
Define_Module(CoastalStudy);
} // namespace inet
