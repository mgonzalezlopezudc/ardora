// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_COASTALCHANNEL_H
#define __ARDORA_COASTALCHANNEL_H

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace inet {

/**
 * Spatial channel in E4CO east / south metres and positive depths below SRVH.
 * The environmental samples are selected at departure. Cache only static
 * terrain visibility, never the received power or a time-dependent delay.
 */
class CoastalChannel
{
  public:
    struct Tap {
        double delay; // s
        double gain; // power relative to the source at 1 m
    };

    struct Result {
        double delay, gain;
        bool blocked;
        double noiseWatts;
        Tap direct, surface;

        double powerGainAt(double elapsed, double duration) const
        {
            if (!(duration > 0) || !std::isfinite(duration) || !std::isfinite(elapsed))
                throw std::invalid_argument("Invalid coastal reception interval");
            double power = 0;
            for (const auto& tap : {direct, surface})
                if (elapsed >= tap.delay && elapsed < tap.delay + duration)
                    power += tap.gain;
            return power;
        }
    };

    static constexpr double horizon = 30 * 86400;

  private:
    struct Profile {
        double speed, noise;
    };
    struct Visibility {
        bool direct, surface;
    };
    struct Entry {
        std::array<double, 6> endpoints{};
        Visibility visible{};
        bool valid = false;
    };

    static constexpr int columns = 217, rows = 201, interval = 21600;
    double west, north, spacing;
    std::vector<double> seabed;
    std::array<Profile, 121> profiles;
    std::array<int, 30> levels;
    mutable std::vector<Entry> cache;

    static int cell(double value, double lower, double step, int count)
    {
        if (!(value >= lower && value < lower + step * count))
            throw std::out_of_range("Outside coastal survey");
        return std::min(int((value - lower) / step), count - 1);
    }

    double bottom(int x, int y) const
    {
        double value = seabed.at(y * columns + x);
        if (value < 0)
            throw std::domain_error("Missing coastal sounding");
        return value;
    }

    // Traverse the exact intersection with each raster cell. Both the straight
    // path and the folded image path attain maximum depth at a segment end.
    Visibility trace(double x, double y, double z, double u, double v, double w) const
    {
        int i = cell(x, west, spacing, columns), j = cell(y, north, spacing, rows);
        const int lastX = cell(u, west, spacing, columns), lastY = cell(v, north, spacing, rows);
        if (!(z >= 0 && z < bottom(i, j) && w >= 0 && w < bottom(lastX, lastY)))
            throw std::domain_error("Endpoint outside coastal water column");
        const int sx = u > x ? 1 : -1, sy = v > y ? 1 : -1;
        double start = 0;
        Visibility visible{true, z > 0 && w > 0};
        for (;;) {
            double tx = i == lastX ? 2 : (west + (i + (sx > 0)) * spacing - x) / (u - x);
            double ty = j == lastY ? 2 : (north + (j + (sy > 0)) * spacing - y) / (v - y);
            double end = std::clamp(std::min(tx, ty), start, 1.0);
            if (end > start) {
                double bed = bottom(i, j);
                for (double t : {start, end}) {
                    visible.direct &= z + t * (w - z) < bed;
                    visible.surface &= std::abs(z - t * (z + w)) < bed;
                }
            }
            if (end == 1)
                return visible;
            if (tx <= ty)
                i += sx;
            if (ty <= tx)
                j += sy;
            start = end;
        }
    }

    Visibility visibility(double x, double y, double z, double u, double v, double w) const
    {
        if (cache.empty())
            return trace(x, y, z, u, v, w);
        const std::array<double, 6> key{x, y, z, u, v, w};
        size_t hash = 0;
        for (auto value : key)
            hash = 31 * hash + std::hash<double>{}(value);
        auto& entry = cache[hash % cache.size()];
        if (!entry.valid || entry.endpoints != key)
            entry = {key, trace(x, y, z, u, v, w), true};
        return entry.visible;
    }

    static void validateTime(double seconds)
    {
        if (!(seconds >= 0 && seconds <= horizon))
            throw std::out_of_range("Outside June 1990 coastal profile");
    }

    void readDepth(const std::filesystem::path& path)
    {
        std::ifstream input(path);
        std::string line;
        seabed.reserve(rows * columns);
        for (int y = 0; y < rows; ++y) {
            if (!std::getline(input, line) || line.empty() || line.size() > 8192 || line.back() == ',')
                throw std::runtime_error("Missing or invalid coastal depth row");
            std::istringstream row(line);
            std::string token;
            for (int x = 0; x < columns; ++x) {
                if (!std::getline(row, token, ','))
                    throw std::runtime_error("Truncated coastal depth row");
                size_t used = 0;
                bool land = token == "land";
                double value = land ? 0 : std::stod(token, &used);
                if (!land && (used != token.size() || !(value == -9999 || (value > 0 && value <= 100))))
                    throw std::runtime_error("Invalid coastal sounding");
                seabed.push_back(value);
            }
            if (std::getline(row, token, ','))
                throw std::runtime_error("Extra coastal sounding");
        }
        if (std::getline(input, line))
            throw std::runtime_error("Extra coastal depth row");
    }

  public:
    explicit CoastalChannel(const std::string& path, size_t cacheCapacity = 256)
    {
        if (cacheCapacity > 4096)
            throw std::invalid_argument("Coastal cache exceeds 4096 entries");
        cache.resize(cacheCapacity);
        std::ifstream input(path);
        std::string schema;
        if (!(input >> schema >> west >> north >> spacing) || schema != "E4CO-v3" ||
                !(west > -1870 && west < -1869 && north > -1340 && north < -1339 && spacing > 11 && spacing < 12))
            throw std::runtime_error("Missing or invalid E4CO-v3 channel");
        int time;
        for (size_t i = 0; i < profiles.size(); ++i) {
            auto& profile = profiles[i];
            if (!(input >> time >> profile.speed >> profile.noise) || time != int(i) * interval ||
                    !(profile.speed >= 1400 && profile.speed <= 1600 && profile.noise > 0 && profile.noise < 1))
                throw std::runtime_error("Missing or invalid coastal profile");
        }
        for (size_t i = 0; i < levels.size(); ++i)
            if (!(input >> time >> levels[i]) || time != int(i) * 86400 + 43200 || levels[i] <= 0 || levels[i] > 10000)
                throw std::runtime_error("Missing or invalid daily gauge level");
        if (input >> schema)
            throw std::runtime_error("Extra coastal input");
        readDepth(std::filesystem::path(path).parent_path() / "../underwater/coruna/data/depth.csv");
    }

    /** Latest gauge record at the departure time, relative to station zero. */
    int levelMillimetres(double seconds) const
    {
        validateTime(seconds);
        return seconds < 43200 ? -9999 : levels.at(size_t((seconds - 43200) / 86400));
    }

    double depth(double x, double y) const
    {
        return bottom(cell(x, west, spacing, columns), cell(y, north, spacing, rows));
    }

    void validateRoute(double x, double y, double z, double u, double v, double w) const
    {
        if (!visibility(x, y, z, u, v, w).direct)
            throw std::domain_error("Route crosses land or seabed");
    }

    Result lookup(double x, double y, double z, double u, double v, double w, double seconds,
                  double frequencyHz = 11520) const
    {
        validateTime(seconds);
        if (!(frequencyHz >= 9440 && frequencyHz <= 13600))
            throw std::out_of_range("Unsupported coastal frequency");
        auto visible = visibility(x, y, z, u, v, w);
        int index = std::min(int(seconds / interval), int(profiles.size()) - 2);
        double fraction = (seconds - index * interval) / interval;
        const auto& a = profiles[index];
        const auto& b = profiles[index + 1];
        double speed = a.speed + fraction * (b.speed - a.speed);
        double noise = (a.noise + fraction * (b.noise - a.noise)) * std::pow(11520 / frequencyHz, 2);
        double range = std::hypot(u - x, v - y);
        double f2 = std::pow(frequencyHz / 1000, 2);
        double absorption = 0.11 * f2 / (1 + f2) + 44 * f2 / (4100 + f2) + 0.000275 * f2 + 0.003;
        auto ray = [&](double vertical, double power) {
            double length = std::hypot(range, vertical);
            double distance = std::max(1.0, length);
            double gain = std::pow(distance, -1.5) * std::pow(10.0, -absorption * (distance - 1) / 10000);
            return Tap{length / speed, power * gain};
        };
        auto direct = ray(w - z, visible.direct ? 1 : 0);
        auto surface = ray(w + z, visible.surface ? 0.25 : 0);
        // Keep a passive channel inside the one-metre reference sphere.
        surface.gain = std::min(surface.gain, 1 - direct.gain);
        double gain = direct.gain + surface.gain;
        return {direct.gain > 0 ? direct.delay : surface.delay, gain, gain == 0, noise, direct, surface};
    }
};

} // namespace inet

#endif
