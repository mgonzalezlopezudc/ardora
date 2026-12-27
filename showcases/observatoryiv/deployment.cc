// SPDX-License-Identifier: LGPL-3.0-or-later
// Hybrid endurance study. Native contacts supply opportunities and elapsed
// service time. Vehicle motion, power, queues and faults evolve independently.
#include "ardora/applications/observatoryiv/Autonomy.h"
#include "ardora/applications/observatoryiv/Traffic.h"
#include "ardora/applications/observatoryfleet/FleetEnvironment.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>

using namespace inet;
using namespace inet::autonomy;
namespace
{
constexpr int N = 512, V = 8;
using Contacts = std::array<double, N>;
using Results = std::map<std::string, double>;
struct Sensor {
    Cell cell;
    int stamp = -1;
};
void require(bool condition)
{
    if (!condition)
        throw std::runtime_error("Invalid deployment state");
}

bool admitted(double receipt, int cutoff) { return receipt >= 0 && receipt < cutoff; }
void controls()
{
    require(admitted(3. * cycle - 1e-6, 3 * cycle) && !admitted(3. * cycle, 3 * cycle));
    Cell test(1);
    test.advance(day, 0, standby);
    require(!test.consume(sense) && test.stored == 0);
    test.advance(2 * day, .001, standby);
    require(test.stored == .998 && test.spill > 0 && test.consume(sense) && test.balanced());
    test.load += 1;
    require(!test.balanced());
    for (double bad : {-1., std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        try {
            test.advance(3 * day, bad, 0);
            require(false);
        } catch (const std::invalid_argument &) {
        }
    }
    for (int seam : {cycle, 2 * cycle, 3 * cycle}) {
        require(forcingTime(seam - 1) == cycle - 1 && forcingTime(seam) == 0 && forcingTime(seam + 1) == 1);
    }
    std::array<Advertisement, 2> peers = {{{0, 1, .1}, {0, 2, .1}}};
    require(choose(peers, 0, true) == 1 && choose(peers, 0, false) == 0);
    peers[1].available = 0;
    require(choose(peers, 0, true) == 0 && choose(peers, period, true) == -1 && !allowed(12000, 60));
    for (double start : {120000., 200000., 230000.}) {
        survey::Battery b;
        b.joules = start;
        b.charging = true;
        b.advance(chargingSeconds(start, 230000));
        require(std::abs(b.joules - 230000) < 1e-6);
    }
}

using Fleet = std::array<survey::Battery, V>;
void vehicle(survey::Battery &b, const traffic::Trip &trip, bool managed, int end, int radioCount)
{
    if (trip.launched) {
        b.advance(trip.depart);
        // Only the two moving legs use propulsion. Hotel demand continues
        // while waiting for clearance or listening at the instrument field.
        for (const auto &leg : trip.legs) {
            if (leg.start >= trip.chargeStart)
                break;
            b.moving = distance(leg.from, leg.to) > 0;
            b.advance(leg.end);
        }
        b.moving = false;
        require(b.spend(.01 * radioCount) && b.joules >= 12000);
        double available = trip.ready - trip.chargeStart;
        double seconds =
            managed ? std::min(available, chargingSeconds(b.joules, .93 * survey::Battery::capacity)) : available;
        b.charging = true;
        b.advance(trip.chargeStart + seconds);
        b.charging = false;
    }
    b.advance(end);
    require(b.balanced() && b.joules >= 12000);
}

Results run(traffic::Traffic &planner, const Contacts &delays, int seed, int policy, int days, std::ostream *trace)
{
    const bool managed = policy == 2;
    std::array<Sensor, N> sensors;
    std::array<Cell, 2 * V> relay;
    Fleet fleetPower;
    Results s;
    for (const char *key : {"offers",       "receipts",  "fresh",      "hits",       "offline",  "tasks",
                            "emergencies",  "replans",   "generation", "spill",      "load",     "initial",
                            "final",        "dock",      "dc",         "conversion", "rejected", "vehicleLoad",
                            "vehicleFinal", "relayLoad", "relayFinal", "secondary",  "held",     "serviceFailures",
                            "alerts",       "episodes",  "sleep",      "tx",         "outage"})
        s[key] = 0;
    s["eligible362"] = s["received362"] = s["blocked362"] = 0;
    s["seed"] = seed;
    s["policy"] = policy;
    s["days"] = days;
    s["clearance"] = 1e6;
    for (int i = 0; i < N; i++)
        sensors[i].cell = Cell(92 + 22 * fleet::draw(seed, 3, i, 0));
    if (trace)
        for (int i = 0; i < N; i++)
            *trace << "I," << i << ',' << sensors[i].cell.initial << '\n';
    for (auto &cell : relay)
        cell = Cell(400);
    bool interrupted = fleet::draw(seed, 90, 0, 0) < .02;
    double lastAlert = -1e9;
    int matched = -1;
    for (int wave = 0; wave < 8 * days; wave++) {
        int start = wave * period, end = start + period;
        int phase = forcingTime(start) / period;
        int date = start / day;
        int onset = fleet::eventStart(seed, date);
        if (wave % 8 == 0) {
            s["episodes"]++;
            if (trace)
                *trace << "A," << date << ',' << onset << '\n';
        }
        bool outage = interrupted && wave == 362;
        s["outage"] += outage;
        navigation::Point current{.08 * std::cos(phase * .31), .08 * std::sin(phase * .31), 0};
        std::array<int, V> tasks;
        for (int j = 0; j < V; j++)
            tasks[j] = allowed(fleetPower[j].joules, 1200) ? j : -1;
        int emergency = phase == 81 ? seed % V : -1;
        auto trips = planner.plan(start, tasks, current, .15, emergency, 600, 610);
        std::array<int, V> paths{}, rx{};
        paths.fill(-1);
        for (int j = 0; j < V; j++) {
            const auto &t = trips[j];
            if (!t.launched) {
                s["held"]++;
                continue;
            }
            require(t.ready < end && t.margin >= -1e-8 && t.underway <= 1200);
            s["clearance"] = std::min(s["clearance"], t.margin + 2.3);
            s["replans"] += t.conflicts;
            if (t.emergency) {
                s["emergencies"]++;
                continue;
            }
            s["tasks"]++;
            std::array<Advertisement, 2> ads;
            for (int k = 0; k < 2; k++) {
                auto &cell = relay[2 * j + k];
                double cost = k ? .014 : .012;
                ads[k] = {double(start), cell.stored, cost};
            }
            paths[j] = choose(ads, t.arrive, managed);
            s["secondary"] += paths[j] == 1;
        }
        double alarm = 1e12;
        for (int i = 0; i < N; i++) {
            auto &site = sensors[i];
            auto &c = site.cell;
            int j = i % V;
            const auto &t = trips[j];
            bool conserve = managed && c.stored < .45 * c.limit;
            bool sleep = conserve && (wave + i / 8) % 2;
            s["sleep"] += sleep;
            bool offer = !sleep && c.consume(sense);
            bool tx = offer && t.launched && !t.emergency && c.consume(transmit);
            s["offers"] += offer;
            s["tx"] += tx;
            double receipt = -1;
            if (tx && delays[i] >= 0 && fleet::draw(seed, 91, i, wave) >= .03) {
                rx[j]++;
                int k = paths[j];
                if (k >= 0 && relay[2 * j + k].consume(k ? .014 : .012)) {
                    if (wave == 362)
                        s["eligible362"]++;
                    if (outage)
                        s["blocked362"]++;
                    else
                        receipt = t.returned + delays[i];
                }
            }
            if (receipt >= end)
                throw std::runtime_error("Service exceeds reserved wave");
            s["serviceFailures"] += tx && receipt < 0;
            // Each source has one replaceable sample, consumed on this poll.
            // Only a new high measurement can trigger a shore alert.
            bool hot = start >= onset && start < onset + 3600;
            int old = site.stamp;
            if (admitted(receipt, days * day)) {
                site.stamp = start;
                s["receipts"]++;
                if (wave == 362)
                    s["received362"]++;
                if (hot)
                    alarm = std::min(alarm, receipt);
            }
            for (int score = start + 600; score < end; score += 1200) {
                int stamp = receipt >= 0 && receipt <= score ? start : old;
                s["fresh"] += stamp >= 0 && score - stamp <= 14400;
            }
            // The supply is a constructed daily average after conversion,
            // with a repeated 30-day low-output interval. No future samples.
            double harvest = policy == 0 ? 0 : (phase >= 144 && phase < 168 ? 4e-6 : 31e-6);
            c.advance(end, harvest, conserve ? 14e-6 : standby);
            if (trace)
                *trace << "S," << wave << ',' << i << ',' << offer << ',' << tx << ',' << receipt << ',' << hot << ','
                       << c.stored << ',' << c.generation << ',' << c.load << ',' << c.spill << '\n';
        }
        if (alarm < end && alarm - lastAlert >= 7200) {
            lastAlert = alarm;
            s["alerts"]++;
            if (alarm >= onset && alarm < onset + 14400 && matched != date) {
                s["hits"]++;
                matched = date;
            }
        }
        for (auto &cell : relay)
            cell.advance(end, 0, .000002);
        for (int j = 0; j < V; j++) {
            auto &b = fleetPower[j];
            vehicle(b, trips[j], managed, end, rx[j]);
            if (trace)
                *trace << "V," << wave << ',' << j << ',' << trips[j].launched << ',' << trips[j].emergency << ','
                       << b.joules << ',' << b.input << ',' << b.accepted << ',' << b.load << ',' << b.conversion << ','
                       << b.rejected << '\n';
        }
    }
    for (auto &sensor : sensors) {
        auto &c = sensor.cell;
        require(c.balanced());
        s["offline"] += c.stored < sense;
        s["initial"] += c.initial;
        s["generation"] += c.generation;
        s["load"] += c.load;
        s["spill"] += c.spill;
        s["final"] += c.stored;
    }
    for (auto &c : relay) {
        require(c.balanced());
        s["relayLoad"] += c.load;
        s["relayFinal"] += c.stored;
        s["spillRelay"] += c.spill;
    }
    for (auto &b : fleetPower) {
        s["vehicleLoad"] += b.load;
        s["dock"] += b.input;
        s["dc"] += b.accepted;
        s["conversion"] += b.conversion;
        s["rejected"] += b.rejected;
        s["vehicleFinal"] += b.joules;
    }
    return s;
}
} // namespace
int main(int argc, char **argv)
{
    controls();
    if (argc == 1)
        return 0;
    if (argc != 6)
        throw std::invalid_argument("contacts firstSeed count days directory");
    std::ifstream input(argv[1]);
    Contacts delays;
    for (auto &x : delays)
        require(bool(input >> x) && (x == -1 || (x > 0 && x <= 600)));
    std::string extra;
    require(!(input >> extra));
    int first = std::stoi(argv[2]), count = std::stoi(argv[3]), days = std::stoi(argv[4]);
    require(first >= 0 && count > 0 && days > 0 && days <= 90);
    traffic::Traffic planner("../coastalchannel/channel-v3.txt");
    std::string folder = argv[5];
    std::ofstream out(folder + "/runs.csv"), trace(folder + "/reference.csv");
    out << std::setprecision(16);
    trace << std::setprecision(16);
    for (int seed = first; seed < first + count; seed++)
        for (int p = 0; p < 3; p++) {
            auto row = run(planner, delays, seed, p, days, seed == first && p == 2 ? &trace : nullptr);
            if (seed == first && p == 0)
                for (auto &[key, value] : row)
                    out << (key == row.begin()->first ? "" : ",") << key;
            if (seed == first && p == 0)
                out << '\n';
            for (auto &[key, value] : row)
                out << (key == row.begin()->first ? "" : ",") << value;
            out << '\n';
        }
    out.flush();
    trace.flush();
    require(out && trace);
}
