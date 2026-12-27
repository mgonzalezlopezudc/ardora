// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/applications/observatoryiv/Traffic.h"
#include "ardora/applications/observatoryfleet/Mission.h"

#include <iostream>

using namespace inet::traffic;

static void check(bool valid, const char *why)
{
    if (!valid)
        throw std::runtime_error(why);
}

template<typename Error, typename F>
static void reject(F attempt)
{
    try {
        attempt();
    }
    catch (const Error&) {
        return;
    }
    throw std::runtime_error("Negative traffic control passed");
}

static void encounters()
{
    Segment a{{0, 0, 5}, {10, 0, 5}, 0, 10};
    check(closest(a, {{3.25, -2, 5}, {3.25, 2, 5}, 1.25, 5.25}) == 0, "Between-sample crossing");
    check(closest(a, {{10, 0, 5}, {0, 0, 5}, 0, 10}) == 0, "Head-on");
    check(closest(a, {{10, 0, 5}, {20, 0, 5}, 10, 20}) == 0, "Shared endpoint");
    check(closest(a, {{4, 0, 7}, {4, 0, 7}, 0, 10}) == 2, "Stationary obstacle");
    check(closest(a, {{0, 3, 5}, {10, 3, 5}, 0, 10}) == 3, "Equal velocities");
    check(std::isinf(closest(a, {{1, 0, 5}, {1, 0, 5}, 11, 12})), "Disjoint intervals");
    check(closest(a, {{1, 0, 5}, {1, 0, 5}, 3, 5}) == 2, "Clamp to overlap");
}

static void water(const std::string& path)
{
    inet::CoastalChannel chart(path);
    reject<std::domain_error>([&] { checkWater(chart, {0, 0, 3}, {1, 1, 4}); });
    reject<std::domain_error>([&] { checkWater(chart, {0, 0, 18}, {1, 1, 18}); });
    reject<std::out_of_range>([&] { checkWater(chart, {0, 0, 5}, {659, 0, 5}); });
    // The centre is in 8.059 m water. One metre east the bed rises to 6.893 m.
    Point p{-1498.013, -1158.892, 4};
    check(chart.depth(p.x, p.y) > 7 && chart.depth(p.x + 2, p.y) < 7, "Neighbouring shoal");
    reject<std::domain_error>([&] { checkWater(chart, p, p); });
    // Both endpoints are safe, but an intervening cell is too shallow.
    Point a{-990.208, -529.754, 4}, b{-792.147, -529.754, 4};
    checkWater(chart, a, a);
    checkWater(chart, b, b);
    reject<std::domain_error>([&] { checkWater(chart, a, b); });
    check(target(0).y == -630 && target(7).y == -765 && instrument(511).x == 237.5 &&
          instrument(511).z == 10 && gateway(1).y == 20, "E4CO geometry");
}

static void verify(const Wave& wave, double start, Point current, double uncertainty)
{
    for (const auto& t : wave) {
        check(t.launched && t.depart >= start && t.ready < start + 10800, "Missed wave");
        check(t.returned == t.chargeStart && t.ready == t.returned + 600, "Charging time");
        double last = t.depart, moving = 0, length = 0;
        Point position = station(t.berth);
        for (const auto& leg : t.legs) {
            double dt = leg.end - leg.start;
            check(last == leg.start && dt > 0 && distance(position, leg.from) == 0, "Track discontinuity");
            if (distance(leg.from, leg.to) > 0) {
                Point throughWater = (leg.to - leg.from) * (1 / dt) - current;
                check(std::abs(norm(throughWater) - 1.5) < 1e-9, "Current correction");
                length += distance(leg.from, leg.to);
                moving += dt;
            }
            position = leg.to;
            last = leg.end;
        }
        check(last == t.ready && distance(position, station(t.berth)) == 0, "Incomplete recovery");
        check(std::abs(moving - t.underway) < 1e-8 && std::abs(length - t.distance) < 1e-8, "Motion accounting");
        double minimum = INFINITY;
        for (const auto& peer : wave) {
            if (&peer == &t)
                continue;
            if (peer.berth == t.berth) {
                check(t.ready <= peer.returned - 20 || peer.ready <= t.returned - 20, "Double approach");
                check(t.depart + 20 <= peer.returned - 20 || t.depart >= peer.ready, "Blocked exit");
                check(std::abs(t.depart - peer.depart) >= 20, "Double launch");
            }
            minimum = std::min(minimum, separation(t, peer));
        }
        check(minimum >= 2 + 2 * uncertainty && minimum - (2 + 2 * uncertainty) == t.margin, "Unprotected track");
    }
}

static void energy(const Trip& t)
{
    inet::survey::Battery battery;
    battery.time = t.depart;
    for (const auto& leg : t.legs) {
        if (leg.start == t.chargeStart)
            break;
        battery.moving = distance(leg.from, leg.to) > 0;
        battery.advance(leg.end);
    }
    double debit = 40 * t.underway + .6 * (t.returned - t.depart);
    check(std::abs(battery.load - debit) < 1e-6 && battery.joules > 12000, "Emergency reserve");
    battery.moving = false;
    battery.charging = true;
    battery.advance(t.ready);
    check(battery.balanced() && battery.accepted > 0, "Recovery charge");
}

// Check each scheduled wave independently of the projection formula.
// Distance is convex over a common interval of constant velocity.
static double minimumDistance(const Segment& a, const Segment& b)
{
    double lo = std::max(a.start, b.start), hi = std::min(a.end, b.end);
    if (lo > hi)
        return INFINITY;
    auto d = [&](double s) { return distance(a.at(s), b.at(s)); };
    for (int k = 0; k < 60; ++k) {
        double left = (2 * lo + hi) / 3, right = (lo + 2 * hi) / 3;
        if (d(left) < d(right))
            hi = right;
        else
            lo = left;
    }
    return d((lo + hi) / 2);
}

static void deployment(const Traffic& planner)
{
    for (int wave = 0; wave < 720; ++wave) {
        int phase = wave % 240;
        double start = wave * 10800.;
        Point current{.08 * std::cos(.31 * phase), .08 * std::sin(.31 * phase), 0};
        for (int alarm = 0; alarm < (phase == 81 ? 8 : 1); ++alarm) {
            auto trips = planner.plan(start, {0, 1, 2, 3, 4, 5, 6, 7}, current, .15, phase == 81 ? alarm : -1, 600, 610);
            std::array<double, 8> minimum;
            minimum.fill(INFINITY);
            for (int i = 0; i < 8; ++i) {
                const auto& t = trips[i];
                check(t.launched && t.underway <= 1200 && t.ready < start + 10800, "Deployment budget");
                for (int j = 0; j < i; ++j)
                    for (const auto& a : t.legs)
                        for (const auto& b : trips[j].legs) {
                            double gap = minimumDistance(a, b);
                            minimum[i] = std::min(minimum[i], gap);
                            minimum[j] = std::min(minimum[j], gap);
                        }
            }
            for (int i = 0; i < 8; ++i)
                check(minimum[i] >= 2.3 && std::abs(minimum[i] - 2.3 - trips[i].margin) < 1e-6,
                      "Independent separation check");
        }
    }
}

int main(int argc, char **argv)
{
    std::string path = argc > 1 ? argv[1] : "../coastalchannel/channel-v3.txt";
    encounters();
    water(path);
    Traffic planner(path);
    deployment(planner);
    std::array<int, 8> sectors{0, 1, 2, 3, 4, 5, 6, 7};
    Point current{.08, .08, 0};
    for (const auto& t : planner.plan(0, sectors, current, INFINITY))
        check(t.hold == Hold::Navigation && !t.launched && t.legs.empty(), "Lost fix");
    for (const auto& t : planner.plan(0, sectors, {.4, .4, 0}, 0))
        check(t.hold == Hold::Current && !t.launched, "Excess flow");
    for (const auto& t : planner.plan(0, sectors, current, 0, -1, 10000))
        check(t.hold == Hold::NoSlot && !t.launched, "Unsafe return");
    reject<std::invalid_argument>([&] { planner.plan(0, sectors, {0, 0, NAN}, 0); });
    reject<std::invalid_argument>([&] { planner.plan(0, sectors, current, -1); });
    reject<std::invalid_argument>([&] { planner.plan(0, {0, 1, 2, 3, 4, 5, 6, 6}, current, 0); });
    // Two separate ports remove the shared approach rule. Only the
    // positional allowance can turn this near miss into a conflict.
    std::array<int, 8> crossing{5, -1, -1, -1, 2, -1, -1, -1};
    auto exact = planner.plan(0, crossing, {}, 0);
    auto guarded = planner.plan(0, crossing, {}, 2);
    check(exact[4].depart == 0 && std::abs(exact[4].margin - 1.77287) < 1e-5, "Nominal crossing changed");
    check(guarded[4].depart == 10 && guarded[4].margin > 4 && guarded[4].conflicts == 1, "Ignored position error");
    check(!guarded[1].launched && guarded[1].hold == Hold::Idle, "Launched without assignment");
    auto before = planner.plan(0, sectors, current, .15);
    auto alarm = planner.plan(0, sectors, current, .15, 0);
    check(alarm[0].arrive < alarm[0].leave && alarm[0].conflicts > before[0].conflicts, "Unsafe reversal accepted");
    check(alarm[0].underway == before[0].underway / 2 && alarm[0].returned < before[0].returned, "Abort distance");
    energy(alarm[0]);
    auto fallback = planner.plan(0, sectors, current, .15, 1);
    check(fallback[1].emergency && fallback[1].returned == before[1].returned &&
          fallback[1].conflicts > before[1].conflicts, "Unsafe early return displaced cleared route");
    auto next = planner.plan(10800, sectors, current, .15);
    check(next[0].launched && !next[0].emergency && next[0].depart > alarm[0].ready, "No return to service");

    // Rotate ownership to cover every vehicle/sector pair, including
    // crossings between the two berth groups. Trigger every single alarm.
    constexpr double start = 89 * 86400 + 7 * 10800;
    for (int offset = 0; offset < 8; ++offset) {
        for (Point flow : {Point{}, current, Point{-.5, 0, 0}, Point{0, .5, 0}}) {
            auto normal = planner.plan(start, sectors, flow, 2);
            verify(normal, start, flow, 2);
            for (int i = 0; i < 8; ++i) {
                auto recovery = planner.plan(start, sectors, flow, 2, i);
                verify(recovery, start, flow, 2);
                for (int j = 0; j < 8; ++j) {
                    const auto& t = recovery[j];
                    check(t.emergency == (i == j) && t.depart == normal[j].depart, "Future alarm influenced launch");
                    if (i != j)
                        check(t.arrive == normal[j].arrive && t.ready == normal[j].ready, "Changed peer reservation");
                    else {
                        check(t.returned <= normal[j].returned, "Recovery overrun");
                        energy(t);
                    }
                }
            }
        }
        std::rotate(sectors.begin(), sectors.begin() + 1, sectors.end());
    }
    std::cout << "Traffic controls passed, including 256 single-vehicle alarms\n";
}
