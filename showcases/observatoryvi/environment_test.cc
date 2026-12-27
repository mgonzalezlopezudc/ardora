#include "ardora/applications/observatoryvi/Environment.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

int main() {
    obvi::Environment e(42), same(42), other(43);
    int events = 0, failed = 0, shared = 0, differing = 0, misses = 0, falseAlarms = 0;
    double minNoise = 10, maxNoise = 0, minGain = 1, maxGain = 0;
    for (int day = 0; day < 365; ++day) {
        e.step(day * 72);
        int onset = e.onset, sector = e.sector;
        assert(onset >= day * 72 + 6 && onset <= day * 72 + 59);
        assert(sector >= 0 && sector < 32);
        same.step(day * 72);
        other.step(day * 72);
        assert(onset == same.onset && sector == same.sector);
        differing += onset != other.onset || sector != other.sector;
        for (int slot = 0; slot < 72; ++slot) {
            e.step(day * 72 + slot);
            assert(e.onset == onset && e.sector == sector);
            int affected = 0;
            for (int i = 0; i < 2048; ++i) {
                bool a = e.affected(i);
                affected += a;
                misses += a && e.temperature(i) < 17;
                falseAlarms += !a && e.temperature(i) >= 17;
                failed += e.failed(i);
            }
            int phase = day * 72 + slot - onset;
            assert(affected == (phase >= 0 && phase < 3 ? 16 : 0));
            if (affected) ++events;
        }
        e.step(onset);
        int first = sector * 64 + 2 * 8 + 1;
        assert(e.affected(first));
        assert(e.affected(first + 3 + 3 * 8));
        e.step(onset + 1);
        assert(!e.affected(first) && e.affected(first + 4));
        for (int s = 0; s < 32; ++s) {
            int i = s * 64;
            double n = e.noise(i), g = e.gain(i, 550), d = e.delay(i, 550);
            minNoise = std::min(minNoise, n); maxNoise = std::max(maxNoise, n);
            minGain = std::min(minGain, g); maxGain = std::max(maxGain, e.gain(i, 0));
            assert(n > 0 && g > 0 && std::isfinite(g));
            assert(e.gain(i, 0) > e.gain(i, 550));
            assert(e.delay(i, 0) > 0 && d > e.delay(i, 0));
            if (e.failed(i) && e.failed(i + 1) && e.failed(i + 8)) ++shared;
        }
    }
    assert(events == 365 * 3 && failed > 0 && shared > 0 && differing > 350 && misses > 0 && falseAlarms > 0);
    assert(e.delay(0, 100, 2) < e.delay(0, 100));
    assert(e.gain(0, 100, 2) > e.gain(0, 100));
    assert(e.delay(0, 100, 50) == e.delay(0, 100));
    e.step(1234); same.step(1234);
    for (int i = 0; i < 2048; ++i) {
        assert(e.temperature(i) == same.temperature(i));
        assert(e.noise(i) == same.noise(i));
        assert(e.failed(i) == same.failed(i));
        assert(e.gain(i, 123) == same.gain(i, 123));
    }
    double n = e.noise(0), g = e.gain(0, 100), d = e.delay(0, 100);
    e.step(1235);
    assert(e.noise(0) != n && e.gain(0, 100) != g && e.delay(0, 100) != d);
    bool threw = false;
    try { e.step(365 * 72); } catch (const std::out_of_range&) { threw = true; }
    assert(threw);
    threw = false;
    try { (void)e.gain(0, std::numeric_limits<double>::quiet_NaN()); } catch (const std::invalid_argument&) { threw = true; }
    assert(threw);
    threw = false;
    try { (void)e.noise(2048); } catch (const std::out_of_range&) { threw = true; }
    assert(threw);
    std::cout << "365 daily events, 1095 active ticks; failures=" << failed
              << " misses=" << misses << " false alarms=" << falseAlarms << " shared sector-days=" << shared << " noise=" << minNoise << ".." << maxNoise
              << " gain=" << minGain << ".." << maxGain << '\n';
}
