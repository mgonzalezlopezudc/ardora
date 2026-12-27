#ifndef __ARDORA_OBSERVATORYVI_ENVIRONMENT_H
#define __ARDORA_OBSERVATORYVI_ENVIRONMENT_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace obvi {

// A deterministic synthetic environment. See showcases/observatoryvi/ENVIRONMENT.md.
struct Environment {
    explicit Environment(int seed) : seed_(hash(static_cast<uint32_t>(seed))) {
        for (int i = 0; i < 2048; ++i) {
            uint32_t h = hash(seed_ ^ static_cast<uint32_t>(i));
            bias_[i] = (unit(h) - 0.5) * 0.24;
            drift_[i] = (unit(hash(h)) - 0.5) * 0.5;
            fouling_[i] = unit(hash(h ^ 0x9e3779b9u));
        }
        step(0);
    }

    void step(int tick) {
        if (tick < 0 || tick >= 365 * 72)
            throw std::out_of_range("environment tick outside campaign");
        tick_ = tick;
        int day = tick / 72;
        uint32_t daily = hash(seed_ ^ static_cast<uint32_t>(day) ^ 0x792f1a3du);
        sector = static_cast<int>(daily % 32);
        onset = day * 72 + 6 + static_cast<int>(hash(daily) % 54);
        phase_ = tick - onset;
        double season = std::sin(6.283185307179586 * (day / 365.0));
        double surface = 0.5 + 0.5 * std::sin(6.283185307179586 * (tick / 216.0) + 0.4);
        for (int s = 0; s < 32; ++s) {
            double x = static_cast<double>(s % 8), y = static_cast<double>(s / 8);
            // Low-frequency fields give nearby sites shared conditions.
            double weather = 0.5 + 0.5 * std::sin(x * 0.42 + y * 0.35 - tick * 0.006);
            double bottom = 105.0 + 14.0 * std::sin(x * 0.4) + 8.0 * std::cos(y * 0.6);
            double position = season + 1.0;
            int lower = position < 1.0 ? 0 : 1;
            double fraction = position - lower;
            constexpr double gains[] = {0.0001433840191351801, 0.00014338191376659151, 0.00014338024839387684};
            constexpr double delays[] = {0.0788932592, 0.078634955, 0.0783771351};
            double snapshotGain = gains[lower] * (1.0 - fraction) + gains[lower + 1] * fraction;
            double snapshotDelay = delays[lower] * (1.0 - fraction) + delays[lower + 1] * fraction;
            double speed = std::sqrt(85.0 * 85.0 + 65.0 * 65.0 + 49.0 * 49.0) / snapshotDelay + 1.5 * (weather - 0.5);
            nuisance_[s] = 1.3 * (weather - 0.5);
            noiseSector_[s] = 0.65 + 0.45 * surface + 0.5 * weather;
            // Synthetic sensitivity to surface state and bottom clearance.
            gainSector_[s] = snapshotGain * (1.0 - 0.18 * surface) * (1.0 - 0.12 * (120.0 - bottom) / 40.0);
            speedSector_[s] = speed;
            outage_[s] = (hash(daily ^ static_cast<uint32_t>(s) ^ 0x46127u) % 200u == 0u);
        }
        season_ = season;
        age_ = tick / (365.0 * 72.0);
    }

    bool affected(int site) const {
        check(site);
        int local = site % 64;
        int x = local % 8, y = local / 8;
        return site / 64 == sector && phase_ >= 0 && phase_ < 3 &&
               x >= 1 + phase_ && x < 5 + phase_ && y >= 2 && y < 6;
    }

    double temperature(int site) const {
        check(site);
        // Measured temperature includes instrument bias and biofouling drift.
        uint32_t spike = hash(seed_ ^ (0xa5a5a5a5u + static_cast<uint32_t>(tick_) * 2048u + site));
        return (spike % 10000u < 2u ? 5. : 0.) + 15.1 + 1.5 * season_ + nuisance_[site / 64] + bias_[site] + age_ * (drift_[site] - 1.8 * fouling_[site]) +
               (affected(site) ? 2.0 : 0.0);
    }

    bool failed(int site) const {
        check(site);
        int s = site / 64;
        int local = site % 64;
        // A sector outage takes a contiguous half-sector; individual failures last a day.
        bool shared = outage_[s] && (local % 8 < 4);
        uint32_t h = hash(seed_ ^ static_cast<uint32_t>(site) ^
                          (static_cast<uint32_t>(tick_ / 72) * 0x9e3779b9u));
        return shared || h % 10000u < static_cast<unsigned>(3.0 + 12.0 * age_ * fouling_[site]);
    }

    double noise(int site) const {
        check(site);
        int local = site % 64;
        return noiseSector_[site / 64] * (1.0 + 0.015 * (local % 8 - 3.5) + 0.01 * (local / 8 - 3.5));
    }

    double gain(int site, double range) const { return gain(site, range, 50.0); }

    double gain(int site, double range, double vertical) const {
        checkRange(site, range);
        if (!std::isfinite(vertical) || vertical < 0) throw std::invalid_argument("invalid vertical separation");
        // Snapshot anchor geometry is 107.005 m horizontal and 49 m vertical.
        constexpr double anchorRangeSquared = 85.0 * 85.0 + 65.0 * 65.0;
        return (anchorRangeSquared + 49.0 * 49.0) / std::max(1.0, range * range + vertical * vertical) * gainSector_[site / 64];
    }

    double delay(int site, double range) const { return delay(site, range, 50.0); }

    double delay(int site, double range, double vertical) const {
        checkRange(site, range);
        if (!std::isfinite(vertical) || vertical < 0) throw std::invalid_argument("invalid vertical separation");
        return std::sqrt(range * range + vertical * vertical) / speedSector_[site / 64];
    }

    int sector = 0;
    int onset = 0;

  private:
    static uint32_t hash(uint32_t x) {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; return x ^ (x >> 16);
    }
    static double unit(uint32_t x) { return x / 4294967295.0; }
    static void check(int site) {
        if (site < 0 || site >= 2048) throw std::out_of_range("invalid site");
    }
    static void checkRange(int site, double range) {
        check(site);
        if (!std::isfinite(range) || range < 0) throw std::invalid_argument("invalid range");
    }
    uint32_t seed_;
    int tick_ = 0, phase_ = 0;
    double season_ = 0, age_ = 0;
    std::array<double, 2048> bias_{}, drift_{}, fouling_{};
    std::array<double, 32> noiseSector_{}, gainSector_{}, speedSector_{}, nuisance_{};
    std::array<bool, 32> outage_{};
};
}
#endif
