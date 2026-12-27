#ifndef ARDORA_OBSERVATORYV_CHANNEL_H
#define ARDORA_OBSERVATORYV_CHANNEL_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace obv {
struct Link { int site, vehicle; double x, y, rx, ry, vx, vy; double offset = 0; };
struct Outcome { bool delivered; double delay, joules; };
namespace channel_detail {
constexpr double pi = 3.14159265358979323846;
inline uint64_t mix(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
inline double uniform(uint64_t key) { return (mix(key) >> 11) * (1.0 / 9007199254740992.0); }
// Linear synthetic depth profile; straight paths use their 25 m mean depth.
inline double speed(int tick, double depth) { return 1494.75 + 0.01 * depth + 5.0 * std::sin(tick * 0.13); }
// 20 kHz, Thorp absorption in dB/km; 1.5 spreading as in a practical profile.
inline double gain(double d) {
    d = std::max(1.0, d);
    constexpr double absorption = 0.11 * 400.0 / 401.0 + 44.0 * 400.0 / 4500.0 + 0.000275 * 400.0 + 0.003;
    return std::pow(d, -1.5) * std::pow(10.0, -absorption * (d - 1.0) / 10000.0);
}
inline double distance(double x, double y, double rx, double ry) {
    return std::hypot(std::hypot(rx-x, ry-y), 50.0);
}
struct Event { double start, duration, distance, arrival, power, rx, ry; uint64_t key; };
using Cell = std::pair<int,int>;
inline Cell cell(double x, double y) { return {static_cast<int>(std::floor(x / 300.0)), static_cast<int>(std::floor(y / 300.0))}; }
}
// Each call is one 1200 s service window. The caller supplies positions at its start.
inline std::vector<Outcome> transmit(const std::vector<Link>& links, int mac, int seed, int tick) {
    using namespace channel_detail;
    if (mac < 0 || mac > 2) throw std::invalid_argument("unknown acoustic access profile");
    const double c = speed(tick, 25.0);
    std::vector<Event> ev; ev.reserve(links.size());
    std::map<Cell, std::vector<size_t>> cells;
    for (size_t i = 0; i < links.size(); ++i) {
        const auto& l = links[i];
        if (!std::isfinite(l.x) || !std::isfinite(l.y) || !std::isfinite(l.rx) || !std::isfinite(l.ry) || !std::isfinite(l.vx) || !std::isfinite(l.vy) || !std::isfinite(l.offset) || l.offset < 0 || l.offset > 1200 || std::abs(l.x) > 1e7 || std::abs(l.y) > 1e7 || std::abs(l.rx) > 1e7 || std::abs(l.ry) > 1e7 || std::abs(l.vx) > 20 || std::abs(l.vy) > 20)
            throw std::invalid_argument("invalid acoustic geometry");
        const uint64_t key = mix(mix(mix(mix(static_cast<uint32_t>(seed) ^ 0x13579bdfULL) ^ (static_cast<uint32_t>(tick) + 0x2468ace0ULL)) ^ (static_cast<uint32_t>(l.site) + 0x12345678ULL)) ^ (static_cast<uint32_t>(l.vehicle) + 0x87654321ULL));
        const double initial = distance(l.x, l.y, l.rx, l.ry);
        // A common offered-load window; profile-specific control and guard time.
        const double base = 100.0 * uniform(key);
        double start = base;
        if (mac == 0) start += 0.7 + 1.5 * uniform(key ^ 11); // tone round and backoff
        if (mac == 1) start += 0.5 + 2.0 * initial / c + uniform(key ^ 13); // distance-aware handshake
        if (mac == 2) start = std::ceil(base / 2.0) * 2.0 + 4.0; // RTS/CTS slot guards
        start += l.offset;
        const double rx = l.rx + l.vx * (start-l.offset), ry = l.ry + l.vy * (start-l.offset);
        const double d = distance(l.x, l.y, rx, ry);
        const double rate = d < 250 ? 2000.0 : (d < 500 ? 1000.0 : 500.0);
        const double duration = 256.0 / rate;
        const double radial = ((rx-l.x)*l.vx + (ry-l.y)*l.vy) / d;
        const double shift = 20000.0 * radial / c;
        const double doppler = 1.0 / (1.0 + (shift/20.0)*(shift/20.0));
        ev.push_back({start,duration,d,start+d/c,gain(d)*doppler,rx,ry,key});
        cells[cell(l.x,l.y)].push_back(i);
    }
    for (auto& entry : cells) std::sort(entry.second.begin(), entry.second.end(), [&](size_t a, size_t b) { return ev[a].start < ev[b].start; });
    std::vector<Outcome> result; result.reserve(links.size());
    for (size_t i = 0; i < links.size(); ++i) {
        const auto& e = ev[i];
        // Noise is a normalized received-power floor, varying with the environment.
        const double noise = 2e-6 * (1.0 + 0.5 * std::sin(tick * 0.17));
        double interference = 0;
        const auto rc = cell(e.rx,e.ry);
        // Explicit 600 m interference horizon, including direct and delayed surface paths.
        for (int dx = -2; dx <= 2; ++dx) for (int dy = -2; dy <= 2; ++dy) {
            auto it = cells.find({rc.first+dx, rc.second+dy});
            if (it == cells.end()) continue;
            const auto& indices = it->second;
            auto p = std::lower_bound(indices.begin(), indices.end(), e.arrival - 1.1, [&](size_t j, double t) { return ev[j].start < t; });
            for (; p != indices.end() && ev[*p].start <= e.arrival + e.duration; ++p) {
                const size_t j = *p;
                if (j == i) continue;
                const double d = distance(links[j].x, links[j].y, e.rx, e.ry);
                if (d > 600.0) continue;
                const double a = ev[j].start + d/c;
                // The surface-reflected echo contributes 20% power, 50 ms later.
                if (a < e.arrival+e.duration && a+ev[j].duration > e.arrival) interference += gain(d);
                if (a+0.05 < e.arrival+e.duration && a+0.05+ev[j].duration > e.arrival) interference += 0.2*gain(d);
            }
        }
        // A delayed self-path is treated as receiver energy, not coherent addition.
        const double sinr = e.power / (noise + interference + 0.2*e.power);
        const double success = std::clamp((sinr-1.0)/4.0, 0.0, 1.0);
        const double delay = e.arrival + e.duration + 0.05;
        const double control = mac == 0 ? 0.08 : (mac == 1 ? 0.15 : 0.20);
        // 1 mW transmit, 0.2 mW while performing the exchange.
        const double joules = 0.001*(e.duration+control) + 0.0002*(control+2*e.distance/c);
        result.push_back({delay <= 1200.0 && uniform(e.key ^ 29) < success, delay, joules});
    }
    return result;
}
}
#endif
