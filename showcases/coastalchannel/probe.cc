// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/coastal/CoastalChannel.h"
#include "ardora/physicallayer/wireless/coastal/CoastalTracker.h"

#include "ardora/physicallayer/wireless/coastal/CoastalReceiver.h"

#include <cstdint>
#include <iomanip>
#include <iostream>

using inet::CoastalChannel;
using inet::CoastalTracker;

static void check(bool valid, const char *why)
{
    if (!valid)
        throw std::runtime_error(why);
}

template<typename Exception, typename Action>
static void rejected(Action action)
{
    try {
        action();
    }
    catch (const Exception&) {
        return;
    }
    throw std::runtime_error("Negative coastal control unexpectedly passed");
}

static void controls(const std::string& path, const CoastalChannel& channel)
{
    check(channel.depth(0, 0) == 20.639 && std::abs(channel.depth(-1296.949, -111.101) - 9.52) < .01,
          "E4CO or EPCO landmark moved");
    check(channel.depth(-1869.835466271424, -1339.4774127566184) == 1.8961017, "NW corner");
    check(channel.depth(658, 1002) == 10.503807, "SE corner");
    check(channel.depth(-1246.523, -1100.638) == 0, "Dry cell");
    rejected<std::out_of_range>([&] { channel.depth(659, 0); });
    rejected<std::out_of_range>([&] { channel.depth(-1870, 0); });
    rejected<std::out_of_range>([&] { channel.depth(0, -1340); });
    rejected<std::out_of_range>([&] { channel.depth(0, 1003); });
    rejected<std::out_of_range>([&] { channel.lookup(0, 0, 10, 0, 0, 1, -0.01); });
    rejected<std::out_of_range>([&] { channel.lookup(0, 0, 10, 0, 0, 1, 2592000.1); });
    rejected<std::out_of_range>([&] { channel.lookup(0, 0, 10, 0, 0, 1, 0, 9439); });
    rejected<std::out_of_range>([&] { channel.lookup(0, 0, 10, 0, 0, 1, 0, 13601); });
    rejected<std::domain_error>([&] { channel.validateRoute(0, 0, -1, 100, 0, 1); });
    rejected<std::domain_error>([&] { channel.validateRoute(0, 0, 20.639, 100, 0, 1); });
    rejected<std::domain_error>([&] { channel.validateRoute(-1269.825, -1100.638, 1, -1223.222, -1100.638, 1); });
    rejected<std::domain_error>([&] { channel.lookup(-1374.681, -727.816, 1, -1176.619, -727.816, 1, 0); });
    auto blocked = channel.lookup(-1269.825, -1100.638, 1, -1223.222, -1100.638, 1, 0);
    check(blocked.blocked && blocked.gain == 0, "Dry crossing was audible");
    check(channel.levelMillimetres(43199.999) == -9999, "Future daily observation leaked");
    for (int day = 0; day < 30; ++day)
        std::cout << "gauge " << day << ' ' << channel.levelMillimetres(day * 86400 + 43200) << '\n';
    check(channel.levelMillimetres(2592000) == 2698, "Missing final gauge record");

    auto pair = channel.lookup(0, 0, 10, 150, 0, 10, 0);
    check(pair.powerGainAt(.09999, .01) == 0 && pair.powerGainAt(.1, .01) == pair.direct.gain &&
          pair.powerGainAt(pair.surface.delay, .01) == pair.gain &&
          pair.powerGainAt(pair.direct.delay + .01, .01) == pair.surface.gain &&
          pair.powerGainAt(pair.surface.delay + .01, .01) == 0, "Shifted half-open tap support");
    auto lone = channel.lookup(0, 0, 10, 150, 0, 0, 0);
    check(lone.surface.gain == 0 && lone.powerGainAt(lone.delay, .1) == lone.direct.gain, "Zero-gain ray");

    // Compare every crossing, including diagonals and diversions, after cache
    // eviction. The 512 sites make 4096 directed queries per profile time.
    CoastalChannel noCache(path, 0), single(path, 1);
    for (double t : {0., 13523.875, 2592000.})
        for (int i = 0; i < 512; ++i)
            for (int j = 0; j < 8; ++j) {
                auto sample = [&](const CoastalChannel& model) {
                    return model.lookup(-200 + 32 * (i % 16), -1300 + 48 * (i / 16), 12,
                                        300 - 67 * j, 200 - 198 * j, 2 + j, t);
                };
                auto expected = sample(noCache);
                for (auto value : {sample(single), sample(channel), sample(channel)})
                    check(!value.blocked && expected.gain == value.gain && expected.delay == value.delay &&
                          expected.surface.delay == value.surface.delay && expected.noiseWatts == value.noiseWatts,
                          "Eviction changed spatial lookup");
            }
    // A final packet may end after the acquisition cutoff. Match the fixed
    // importer's one-second packet and cache bounds at nanosecond resolution.
    constexpr int64_t tickRate = 1000000000;
    constexpr int64_t lastDeparture = 2592000LL * tickRate - 1;
    auto last = single.lookup(-200, -1300, 12, 300, 200, 12, lastDeparture / double(tickRate));
    auto arrivalEnd = lastDeparture + tickRate + int64_t(std::ceil(last.surface.delay * tickRate));
    auto retentionEnd = arrivalEnd + tickRate;
    check(arrivalEnd > lastDeparture && arrivalEnd < INT64_MAX / 2 && retentionEnd > arrivalEnd,
          "Last burst exceeds dimensional time or retention limit");
    single.lookup(0, 0, 10, 100, 0, 10, 1);
    check(last.powerGainAt(last.surface.delay, 1) == last.gain &&
          last.powerGainAt(last.surface.delay + 1, 1) == 0, "In-flight rays changed after eviction");

    // Constant radial receiver velocity. Solve arrival against the receiver
    // position at the leading edge, then compare with the closed-form oracle.
    for (double speed : {-2., 2.}) {
        double delay = 0;
        for (int step = 0; step < 6; ++step)
            delay = channel.lookup(0, 0, 10, 150 + speed * delay, 0, 10, 0).delay;
        check(std::abs(delay - 150 / (1500 - speed)) < 1e-12, "Moving receiver");
    }
    using Receiver = inet::CoastalReceiver;
    for (int length : {11, 65})
        rejected<std::invalid_argument>([&] { Receiver::errorRate(1, length, true); });
    for (int length : {49, 51, 589, 591})
        rejected<std::invalid_argument>([&] { Receiver::errorRate(1, length, false); });
    rejected<std::invalid_argument>([] { Receiver::errorRate(1, 50, false, 7999); });
    rejected<std::invalid_argument>([] { Receiver::errorRate(1, 50, false, 8000, 11519); });
    rejected<std::invalid_argument>([] { Receiver::errorRate(1, 50, false, 8000, 11520, 4161); });
    rejected<std::invalid_argument>([] { Receiver::errorRate(-1, 50, false); });
    for (bool control : {true, false})
        for (int length = control ? 12 : 50; length <= (control ? 64 : 590); length += control ? 1 : 36)
            for (double db : {5., 7., 9.}) {
                double snir = std::pow(10., db / 10) * 8000 / 4160;
                std::cout << "bpsk " << control << ' ' << length << ' ' << db << ' '
                          << Receiver::errorRate(snir, length, control) << '\n';
            }

    CoastalTracker tracked, untracked;
    int index = 0;
    for (double speed : {-2., -2., 2., 2., 2., 2., 2., 2.}) {
        double start = 2.013 + index * .1765 + (index == 7 ? 2 : 0);
        double duration = index % 2 ? .03 : .04;
        bool detected = index != 4;
        std::cout << "motion " << index << ' ' << start << ' ' << duration << ' ' << speed << ' '
                  << tracked.observe(start, speed, duration, detected) << ' '
                  << untracked.observe(start, speed, duration, detected, false) << '\n';
        ++index;
    }
    rejected<std::invalid_argument>([&] { tracked.observe(2, 0, .1, true); });
}

int main(int argc, char **argv)
{
    try {
        check(argc == 2, "Expected E4CO-v3 path");
        CoastalChannel channel(argv[1]);
        std::cout << std::setprecision(17);
        controls(argv[1], channel);
        double x, y, z, u, v, w, t, f;
        while (std::cin >> x >> y >> z >> u >> v >> w >> t >> f) {
            auto result = channel.lookup(x, y, z, u, v, w, t, f);
            std::cout << "taps " << result.direct.delay << ' ' << result.direct.gain << ' '
                      << result.surface.delay << ' ' << result.surface.gain << ' ' << result.noiseWatts << '\n';
        }
        check(std::cin.eof(), "Invalid query");
        return 0;
    }
    catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
