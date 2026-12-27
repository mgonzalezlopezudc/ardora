// SPDX-License-Identifier: LGPL-3.0-or-later
#include <omnetpp.h>
#include "ardora/applications/observatoryfleet/FleetEnvironment.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <vector>

namespace inet {
using namespace omnetpp;

namespace {
constexpr int PERIOD = 10800, TICK = 1200, SECTORS = 4;
constexpr double SPEED = 1.5, STANDBY = 0.6, DRIVE = 40, LISTEN = 2, RESERVE = 12000;
enum Event { SAMPLE, DISPATCH, TASK, ARRIVE, POLL, MANIFEST, HOME, JOIN, GRANT, RELEASE,
             OFFLOAD, RADIO, SATELLITE, ARRIVAL, SCORE, HALF, FULL, FIX, RANGE, ECHO, TIMEOUT };

using namespace fleet;

struct Reading {
    int site, stamp;
    double temperature;
};

struct Load : cPacket {
    std::vector<Reading> records;
    int sector, cycle;
    Load(int sector, int cycle) : cPacket("survey", MANIFEST), sector(sector), cycle(cycle) {}
    Load *dup() const override { return new Load(*this); }
};

struct Job : cMessage {
    int sector, cycle;
    Job(int sector, int cycle) : cMessage("assignment", TASK), sector(sector), cycle(cycle) {}
    Job *dup() const override { return new Job(*this); }
};

struct Beacon : cMessage {
    double position;
    Beacon(double position) : cMessage("range", RANGE), position(position) {}
    Beacon *dup() const override { return new Beacon(*this); }
};

class FleetModule : public cSimpleModule
{
  protected:
    int trial = 0;
    void initialize() override
    {
        trial = getParentModule()->par("trial");
        if (trial < 0)
            throw cRuntimeError("A nonnegative trial number is required");
    }
    void deliver(cMessage *msg, const char *target, int index = -1, double delay = 0)
    {
        sendDirect(msg, SimTime(delay), SIMTIME_ZERO, getParentModule()->getSubmodule(target, index)->gate("in"));
    }
    void openTrace(std::ofstream& trace)
    {
        std::filesystem::path path(par("trace").stringValue());
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path());
        trace.open(path);
        if (!trace)
            throw cRuntimeError("Could not write fleet trace %s", path.string().c_str());
        trace.exceptions(std::ios::badbit | std::ios::failbit);
        trace << std::setprecision(15);
    }
    void label(const std::string& text) const { getDisplayString().setTagArg("t", 0, text.c_str()); }
    double now() const { return simTime().dbl(); }
};
} // namespace

class SeabedArray : public FleetModule
{
    struct Site {
        double battery;
        std::deque<Reading> queue;
        bool alarm = false;
    };
    std::vector<Site> sites;
    cMessage *sample = nullptr;
    int generated = 0, overflow = 0, collected = 0, lost = 0, dead = 0, warm = 0;
    double firstDepletion = -1, initial = 0, energy = 0, last = 0;

    bool spend(Site& site, double joules, double since)
    {
        if (site.battery <= 0)
            return false;
        energy += std::min(site.battery, joules);
        if (site.battery <= joules) {
            double when = since + (now() - since) * site.battery / joules;
            firstDepletion = firstDepletion < 0 ? when : std::min(firstDepletion, when);
            dead++;
        }
        site.battery = std::max(0.0, site.battery - joules);
        return site.battery > 0;
    }

    void accrue()
    {
        for (auto& site : sites)
            spend(site, (now() - last) * 36e-6, last);
        last = now();
    }

    void initialize() override
    {
        FleetModule::initialize();
        int n = par("sites");
        if (n < 1 || n > 128 || par("initialEnergy").doubleValue() <= 0 || par("lossScale").doubleValue() < 0)
            throw cRuntimeError("Invalid array size, supply or propagation setting");
        for (int i = 0; i < n; ++i) {
            double joules = par("initialEnergy").doubleValue() + 42 * draw(trial, 2, 4*i + getIndex(), 0);
            sites.push_back({joules, {}, false});
            initial += joules;
        }
        sample = new cMessage("acquire", SAMPLE);
        scheduleAt(SIMTIME_ZERO, sample);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg->getKind() == RANGE) {
            // Surveyed transponder at the collection point. Return propagation
            // uses the physical displacement, never the onboard estimate.
            auto ping = check_and_cast<Beacon *>(msg);
            double distance = std::abs(ping->position - (600 + 150 * getIndex()));
            ping->position = 600 + 150 * getIndex();
            ping->setKind(ECHO);
            deliver(ping, "auv", msg->getSenderModule()->getIndex(), distance / 1500);
            return;
        }
        accrue();
        if (msg == sample) {
            int t = int(now());
            warm = 0;
            for (int i = 0; i < int(sites.size()); ++i) {
                auto& site = sites[i];
                bool regular = t % PERIOD == 0;
                if ((!regular && !par("adaptive").boolValue()) || !spend(site, .00480816, now()))
                    continue;
                int id = 4*i + getIndex();
                double value = field(trial, id, t) + .1 * (draw(trial, 3, id, t) - .5);
                bool hot = value >= 15;
                warm += hot;
                if (regular || hot != site.alarm) {
                    if (site.queue.size() == 8) {
                        site.queue.pop_front();
                        overflow++;
                    }
                    site.queue.push_back({id, t, value});
                    generated++;
                }
                site.alarm = hot;
            }
            // The simulation end event follows other events at the same time.
            // Exclude the first acquisition of the following deployment.
            if (t + TICK < DAY * getParentModule()->par("days").intValue())
                scheduleAfter(TICK, sample);
            return;
        }
        auto task = check_and_cast<Job *>(msg);
        auto load = new Load(getIndex(), task->cycle);
        int vehicle = msg->getSenderModule()->getIndex();
        // One 2 s reservation per site. The service abstraction resolves all
        // attempts at poll time and releases the manifest after the last slot.
        double fading = LegacyBatch::failure(now());
        for (auto& site : sites) {
            for (auto it = site.queue.begin(); it != site.queue.end(); ) {
                if (!spend(site, LegacyBatch::transmitJ(), now()))
                    break;
                double risk = fading * par("lossScale").doubleValue();
                if (draw(trial, 4 + task->cycle, it->site, it->stamp) < risk) {
                    ++lost;
                    ++it;
                }
                else {
                    load->records.push_back(*it);
                    it = site.queue.erase(it);
                    ++collected;
                }
            }
        }
        load->setByteLength(41 * load->records.size());
        deliver(load, "auv", vehicle, LegacyBatch::service(sites.size()));
        delete task;
    }

    void refreshDisplay() const override
    {
        label(std::to_string(sites.size()-dead) + " active | " + std::to_string(warm) + " warm");
    }

    void finish() override
    {
        accrue();
        int queued = 0;
        double remaining = 0;
        for (auto& site : sites) {
            queued += site.queue.size();
            remaining += site.battery;
        }
        recordScalar("initialJ", initial);
        recordScalar("remainingJ", remaining);
        recordScalar("loadJ", energy);
        recordScalar("generated", generated);
        recordScalar("collected", collected);
        recordScalar("lostAttempts", lost);
        recordScalar("queued", queued);
        recordScalar("overflow", overflow);
        recordScalar("depleted", dead);
        recordScalar("firstDepletion", firstDepletion);
    }

  public:
    ~SeabedArray() override { cancelAndDelete(sample); }
};

Define_Module(SeabedArray);

class SurveyVehicle : public FleetModule
{
    enum Mode { IDLE, OUT, FIXING, ADJUST, COLLECT, RETURN, WAIT, CHARGING };
    Mode mode = IDLE;
    double battery = 0, capacity = 0, last = 0, chargeRate = 0, input = 0, efficiency = 0;
    double drive = 0, hotel = 0, listen = 0, generated = 0, supplied = 0, clipped = 0;
    double distance = 0, position = 0, pingTime = 0, squaredError = 0;
    double correction = 0;
    int peerFixes = 0, fixes = 0, visits = 0, missed = 0, refused = 0, trips = 0, flat = 0;
    Job *job = nullptr;
    Load *load = nullptr;
    std::deque<Job *> backlog;
    cMessage *timer = nullptr;

    void accrue()
    {
        double seconds = now() - last;
        last = now();
        double propulsion = mode == OUT || mode == ADJUST || mode == RETURN ? DRIVE : 0;
        double radio = mode == FIXING || mode == COLLECT ? LISTEN : 0;
        double drawW = STANDBY + propulsion + radio;
        double duration = chargeRate >= drawW ? seconds : std::min(seconds, battery / (drawW - chargeRate));
        drive += duration * propulsion;
        listen += duration * radio;
        hotel += duration * STANDBY;
        generated += duration * chargeRate;
        supplied += duration * chargeRate / efficiency;
        battery += duration * (chargeRate - drawW);
        clipped += std::max(0.0, battery - capacity);
        battery = std::clamp(battery, 0.0, capacity);
        if (duration < seconds)
            flat = 1;
    }

    void later(int kind, double seconds)
    {
        timer->setKind(kind);
        scheduleAfter(SimTime(seconds), timer);
    }

    void depart()
    {
        mode = IDLE;
        while (!backlog.empty()) {
            job = backlog.front();
            backlog.pop_front();
            distance = 600 + 150 * job->sector;
            double budget = 2 * distance / SPEED * (DRIVE + STANDBY) + 265 * (STANDBY + LISTEN) + RESERVE;
            if (battery >= budget && now() + 1800 <= (job->cycle + 1) * PERIOD) {
                mode = OUT;
                later(ARRIVE, distance / SPEED);
                return;
            }
            refused++;
            delete job;
            job = nullptr;
        }
    }

    void visit()
    {
        visits++;
        squaredError += (position - distance) * (position - distance);
        if (std::abs(position - distance) > 40) {
            mode = RETURN;
            later(HOME, position / SPEED);
        }
        else {
            mode = COLLECT;
            auto poll = job->dup();
            poll->setKind(POLL);
            deliver(poll, "array", job->sector, std::abs(position - distance) / 1500);
        }
    }

    void charge()
    {
        // The measured DC efficiency is one constant operating point. Reduced
        // current above 80% is a separate sensitivity assumption.
        mode = CHARGING;
        bool fast = battery < .8 * capacity - 1e-5;
        chargeRate = input * efficiency * (fast ? 1 : .5);
        double target = capacity * (fast ? .8 : .95);
        later(fast ? HALF : FULL, std::max(0.0, target - battery) / (chargeRate - STANDBY));
    }

    void initialize() override
    {
        FleetModule::initialize();
        capacity = par("battery");
        input = par("inputPower");
        efficiency = par("efficiency");
        if (!(capacity > 0 && efficiency > 0 && efficiency <= 1 && input * efficiency / 2 > STANDBY))
            throw cRuntimeError("Invalid vehicle battery or charging curve");
        battery = capacity * .95;
        timer = new cMessage("waypoint");
    }

    void handleMessage(cMessage *msg) override
    {
        accrue();
        switch (msg->getKind()) {
            case TASK:
                backlog.push_back(check_and_cast<Job *>(msg));
                if (mode == IDLE)
                    depart();
                break;
            case RANGE: {
                auto peer = check_and_cast<Beacon *>(msg);
                // Only a vehicle already holding station after its own successful
                // fix can serve as a navigation reference for the next sector.
                if (mode == COLLECT && correction > 0) {
                    double delay = 2 * std::abs(peer->position - position) / 1500;
                    peer->position = distance;
                    peer->setKind(ECHO);
                    deliver(peer, "auv", msg->getSenderModule()->getIndex(), delay);
                }
                else
                    delete peer;
                break;
            }
            case ARRIVE:
                // The controller integrates commanded speed. The plant is
                // slower owing to an unmeasured opposing current.
                correction = 0;
                position = distance * (.93 + .05 * draw(trial, 8, getIndex(), job->cycle));
                if (par("correctPosition").boolValue()) {
                    mode = FIXING;
                    pingTime = now();
                    if (par("beaconAvailable").boolValue())
                        deliver(new Beacon(position), "array", job->sector, (distance-position)/1500);
                    else if (getIndex() > 0 && par("peerRanging").boolValue())
                        deliver(new Beacon(position), "auv", getIndex()-1);
                    later(TIMEOUT, 1);
                }
                else
                    visit();
                break;
            case ECHO: {
                auto beacon = check_and_cast<Beacon *>(msg);
                if (mode == FIXING && beacon->position <= distance) {
                    cancelEvent(timer);
                    // A surveyed response and a known side of approach resolve
                    // the one-dimensional range ambiguity. No plant state is read.
                    double range = (now() - pingTime) * 750;
                    if (beacon->position < distance) {
                        // The preceding AUV is behind us on the surveyed line.
                        correction = distance - (beacon->position + range);
                        peerFixes++;
                    }
                    else
                        correction = range;
                    if (correction > 0 && correction < 100) {
                        mode = ADJUST;
                        fixes++;
                        later(FIX, correction / SPEED);
                    }
                    else {
                        correction = 0;
                        visit();
                    }
                }
                delete beacon;
                break;
            }
            case FIX:
                position += correction;
                visit();
                break;
            case TIMEOUT:
                visit();
                break;
            case MANIFEST:
                load = check_and_cast<Load *>(msg);
                mode = RETURN;
                later(HOME, position / SPEED);
                break;
            case HOME: {
                if (load) {
                    load->setKind(OFFLOAD);
                    deliver(load, "gateway", job->sector % 2);
                    load = nullptr;
                    trips++;
                }
                else
                    missed++;
                position = 0;
                mode = WAIT;
                auto berth = job;
                job = nullptr;
                berth->setKind(JOIN);
                deliver(berth, "dock");
                break;
            }
            case GRANT:
                if (mode != WAIT)
                    throw cRuntimeError("Unexpected berth grant");
                delete msg;
                charge();
                break;
            case HALF:
                charge();
                break;
            case FULL:
                chargeRate = 0;
                deliver(new cMessage("charged", RELEASE), "dock");
                depart();
                break;
            default:
                throw cRuntimeError("Unexpected fleet message");
        }
    }

    void refreshDisplay() const override
    {
        const char *names[] = {"Ready", "Outbound", "Ranging", "Adjusting", "Listening", "Returning", "Waiting", "Charging"};
        label(std::string(names[mode]) + " | " + std::to_string(int(100*battery/capacity)) + "%");
    }

    void finish() override
    {
        accrue();
        recordScalar("initialJ", .95 * capacity);
        recordScalar("remainingJ", battery);
        recordScalar("propulsionJ", drive);
        recordScalar("hotelJ", hotel);
        recordScalar("listeningJ", listen);
        recordScalar("generatedJ", generated);
        recordScalar("suppliedJ", supplied);
        recordScalar("clippedJ", clipped);
        recordScalar("visits", visits);
        recordScalar("fixes", fixes);
        recordScalar("peerFixes", peerFixes);
        recordScalar("squaredError", squaredError);
        recordScalar("missions", trips);
        recordScalar("missed", missed);
        recordScalar("refused", refused);
        recordScalar("flat", flat);
        recordScalar("pending", backlog.size() + (job != nullptr));
    }

  public:
    ~SurveyVehicle() override
    {
        cancelAndDelete(timer);
        delete job;
        delete load;
        for (auto task : backlog)
            delete task;
    }
};

Define_Module(SurveyVehicle);

class DispatchDock : public FleetModule
{
    struct Visit { int vehicle; Job *job; };
    std::deque<Visit> queue;
    std::ofstream trace;
    cMessage *dispatch = nullptr;
    int owner = -1, tasks = 0, skipped = 0, reassigned = 0, grants = 0, releases = 0, maxQueue = 0;

    void log(const char *action, int vehicle, int cycle = -1, int sector = -1)
    {
        trace << simTime().str() << ',' << action << ',' << vehicle << ',' << cycle << ',' << sector << '\n';
    }

    void serve()
    {
        if (owner < 0 && !queue.empty()) {
            auto visit = queue.front();
            queue.pop_front();
            owner = visit.vehicle;
            grants++;
            log("grant", owner, visit.job->cycle, visit.job->sector);
            visit.job->setKind(GRANT);
            deliver(visit.job, "auv", owner);
        }
    }

    void initialize() override
    {
        FleetModule::initialize();
        openTrace(trace);
        trace << "time,action,vehicle,cycle,sector\n";
        dispatch = new cMessage("dispatch", DISPATCH);
        scheduleAt(1800, dispatch);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == dispatch) {
            int cycle = int(now()) / PERIOD;
            bool failed = par("faults").boolValue() && now() >= 5*DAY && now() < 8*DAY;
            for (int sector = 0; sector < SECTORS; sector++) {
                int vehicle = sector;
                tasks++;
                if (failed && sector == 1) {
                    if (!par("recover").boolValue()) {
                        skipped++;
                        log("skipped", -1, cycle, sector);
                        continue;
                    }
                    // Rotate the extra sortie among the three operational vehicles.
                    vehicle = std::array<int, 3>{0, 2, 3}[cycle % 3];
                    reassigned++;
                }
                log("task", vehicle, cycle, sector);
                deliver(new Job(sector, cycle), "auv", vehicle);
            }
            scheduleAfter(PERIOD, dispatch);
        }
        else if (msg->getKind() == JOIN) {
            int vehicle = msg->getSenderModule()->getIndex();
            auto task = check_and_cast<Job *>(msg);
            log("join", vehicle, task->cycle, task->sector);
            queue.push_back({vehicle, task});
            serve();
            maxQueue = std::max(maxQueue, int(queue.size()));
        }
        else {
            if (msg->getKind() != RELEASE || msg->getSenderModule()->getIndex() != owner)
                throw cRuntimeError("Berth release by non-owner");
            log("release", owner);
            owner = -1;
            releases++;
            delete msg;
            serve();
        }
    }

    void refreshDisplay() const override
    {
        label(owner < 0 ? "Berth available" : "Charging AUV " + std::to_string(owner));
    }

    void finish() override
    {
        trace.close();
        recordScalar("tasks", tasks);
        recordScalar("skipped", skipped);
        recordScalar("reassigned", reassigned);
        recordScalar("grants", grants);
        recordScalar("releases", releases);
        recordScalar("maxQueue", maxQueue);
    }

  public:
    ~DispatchDock() override
    {
        cancelAndDelete(dispatch);
        for (auto visit : queue)
            delete visit.job;
    }
};

Define_Module(DispatchDock);
} // namespace inet

namespace inet {

class FleetGateway : public FleetModule
{
    int accepted = 0, dropped = 0, rerouted = 0, satellite = 0, radio = 0;
    simtime_t radioFree, satelliteFree;

    void handleMessage(cMessage *msg) override
    {
        auto load = check_and_cast<Load *>(msg);
        int n = load->records.size();
        if (load->getKind() == OFFLOAD)
            accepted += n;
        int day = int(now()) / DAY;
        bool down = par("faults").boolValue() && day >= 11 + getIndex() && day < 13 + getIndex();
        if (down && !par("recover").boolValue()) {
            dropped += n;
            delete load;
            return;
        }
        if (down && load->getKind() == OFFLOAD) {
            rerouted += n;
            load->setKind(RADIO);
            deliver(load, "gateway", 1-getIndex(), 1);
            return;
        }
        // A single manifest is complete when the last record clears the
        // selected service. Availability is sampled at admission.
        auto& next = down ? satelliteFree : radioFree;
        if (down)
            satellite += n;
        else
            radio += n;
        next = std::max(next, simTime()) + SimTime(n * (down ? 3.0 : 1.5));
        load->setKind(down ? SATELLITE : ARRIVAL);
        deliver(load, "shore", -1, (next - simTime()).dbl() + (down ? 30 : .1));
    }

    void refreshDisplay() const override
    {
        label(std::to_string(radio) + " VHF | " + std::to_string(satellite) + " SAT");
    }

    void finish() override
    {
        recordScalar("accepted", accepted);
        recordScalar("dropped", dropped);
        recordScalar("rerouted", rerouted);
        recordScalar("satellite", satellite);
        recordScalar("radio", radio);
    }
};

Define_Module(FleetGateway);

class WatchStation : public FleetModule
{
    struct Episode { double latency = -1; int source = -1; };
    std::vector<Episode> episodes;
    std::vector<Reading> latest;
    std::ofstream trace;
    int delivered = 0, warnings = 0, scored = 0, covered = 0;
    double squaredError = 0, totalAge = 0;
    cMessage *score = nullptr;

    void initialize() override
    {
        FleetModule::initialize();
        int days = par("days");
        if (days < 1 || days > 365 || par("sites").intValue() < 1 || par("sites").intValue() > 128)
            throw cRuntimeError("Invalid study size");
        episodes.resize(days);
        latest.resize(4 * par("sites").intValue(), {-1, -1, 12});
        openTrace(trace);
        trace << "day,start,source,latency\n";
        score = new cMessage("score field", SCORE);
        scheduleAt(600, score);
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == score) {
            for (int i = 0; i < int(latest.size()); ++i) {
                double error = latest[i].temperature - field(trial, i, int(now()));
                squaredError += error * error;
                covered += latest[i].stamp >= 0 && now() - latest[i].stamp < PERIOD;
                scored++;
            }
            scheduleAfter(TICK, score);
            return;
        }
        auto load = check_and_cast<Load *>(msg);
        for (auto r : load->records) {
            if (r.site < 0 || r.site >= int(latest.size()) || r.stamp < 0 || r.stamp > now() ||
                r.stamp / DAY >= int(episodes.size()) || !std::isfinite(r.temperature))
                throw cRuntimeError("Invalid observation in manifest");
            double age = now() - r.stamp;
            delivered++;
            totalAge += age;
            if (r.stamp > latest[r.site].stamp)
                latest[r.site] = r;
            // Group decisions by acquisition day for scoring. Ground truth
            // supplies the latency origin only after the threshold decision.
            auto& e = episodes[r.stamp / DAY];
            if (r.temperature >= 15 && age < PERIOD && e.source < 0) {
                e = {now() - eventStart(trial, r.stamp / DAY), r.site};
                warnings++;
                EV_INFO << "Warning from site " << r.site << " aged " << age << " s" << endl;
            }
        }
        delete load;
    }

    void refreshDisplay() const override
    {
        label("Day " + std::to_string(1 + int(now())/DAY) + " | " + std::to_string(warnings) + " warnings");
    }

    void finish() override
    {
        for (int day = 0; day < int(episodes.size()); ++day)
            trace << day << ',' << eventStart(trial, day) << ',' << episodes[day].source << ',' << episodes[day].latency << '\n';
        trace.close();
        recordScalar("delivered", delivered);
        recordScalar("warnings", warnings);
        recordScalar("scoreCount", scored);
        recordScalar("covered", covered);
        recordScalar("squaredError", squaredError);
        recordScalar("ageTotal", totalAge);
    }

  public:
    ~WatchStation() override { cancelAndDelete(score); }
};

Define_Module(WatchStation);

} // namespace inet
