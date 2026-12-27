// SPDX-License-Identifier: LGPL-3.0-or-later
#ifndef __ARDORA_NAVIGATION_H
#define __ARDORA_NAVIGATION_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace inet::navigation {

// Local right-handed north, east, down frame. SI units throughout.
struct Point {
    double x = 0, y = 0, z = 0;
};

inline Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point operator*(Point a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double norm(Point p) { return std::hypot(p.x, p.y, p.z); }
inline double distance(Point a, Point b) { return norm(a - b); }
inline bool finite(Point p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
inline Point rotate(Point p, double yaw)
{
    return {p.x * cos(yaw) - p.y * sin(yaw), p.x * sin(yaw) + p.y * cos(yaw), p.z};
}

struct Range {
    Point anchor;
    double meters;
    double sigma;
};

struct Fix {
    Point position;
    Point sigma;
    bool valid = false;
};

// Difference squared slant ranges against the first anchor. The remaining
// two unknowns are horizontal offsets from that anchor at measured depth.
inline Fix solve(const std::vector<Range>& ranges, double depth, double depthSigma)
{
    if (ranges.size() < 3 || !std::isfinite(depth) || !std::isfinite(depthSigma) || depthSigma < 0)
        return {};
    const auto& base = ranges.front();
    double xx = 0, xy = 0, yy = 0, xh = 0, yh = 0;
    for (const auto& r : ranges) {
        if (!finite(r.anchor) || !std::isfinite(r.meters) || r.meters < 0 || !std::isfinite(r.sigma) || r.sigma < 0)
            return {};
        auto a = r.anchor - base.anchor;
        double h = (base.meters * base.meters - r.meters * r.meters +
                    a.x * a.x + a.y * a.y + a.z * a.z) / 2 - a.z * (depth - base.anchor.z);
        xx += a.x * a.x;
        xy += a.x * a.y;
        yy += a.y * a.y;
        xh += a.x * h;
        yh += a.y * h;
    }
    double det = xx * yy - xy * xy;
    if (!(det > 1e-8 * (xx + yy) * (xx + yy)))
        return {};
    auto project = [&](double x, double y) -> Point {
        return {(yy * x - xy * y) / det, (xx * y - xy * x) / det, 0};
    };
    auto p = base.anchor + project(xh, yh);
    p.z = depth;
    // Propagate the shared reference and depth errors once per solution.
    Point shared, vertical, sigma{0, 0, depthSigma};
    auto accumulate = [&](Point error) {
        sigma.x = std::hypot(sigma.x, error.x);
        sigma.y = std::hypot(sigma.y, error.y);
    };
    for (const auto& r : ranges) {
        auto a = r.anchor - base.anchor;
        auto weight = project(a.x, a.y);
        accumulate(weight * (r.meters * r.sigma));
        shared = shared + weight;
        vertical = vertical + weight * a.z;
    }
    accumulate(shared * (base.meters * base.sigma));
    accumulate(vertical * depthSigma);
    if (!finite(p) || !finite(sigma))
        return {};
    for (const auto& r : ranges)
        if (std::abs(distance(p, r.anchor) - r.meters) > 1e-5 + 6 * (norm(sigma) + r.sigma))
            return {};
    return {p, sigma, true};
}

struct Motion {
    double stamp = 0;
    Point acceleration; // Body axes, gravity removed.
    double yawRate = 0, compass = 0;
    Point dvl;
    bool bottomLock = false;
    bool depthValid = false;
    double depth = 0;
    double accelerationSigma = 0, dvlSigma = 0, depthSigma = 0;
};

class Navigator
{
  private:
    Point location, uncertainty, velocity, bias;
    double yaw = 0, gyroBias = 0, sampleTime = 0;
    double lastFix = -1, velocitySigma = 0;
    uint64_t lastId = 0;
    bool geometry = false;
    static constexpr double maxAge = 5;

  public:
    Navigator(Point initial = {}, Point speed = {}, Point sigma = {}) :
        location(initial), uncertainty(sigma), velocity(speed) {}

    Point position() const { return location; }
    Point projectTo(double now) const { return location + velocity * (now - sampleTime); }
    Point sigma() const { return uncertainty; }
    Point speed() const { return velocity; }
    Point accelerationBias() const { return bias; }
    double heading() const { return yaw; }
    double rateBias() const { return gyroBias; }
    double age(double now) const { return lastFix < 0 ? std::numeric_limits<double>::infinity() : now - lastFix; }

    bool advance(const Motion& m, bool useDvl = true, bool useDepth = true)
    {
        double dt = m.stamp - sampleTime;
        if (!(dt > 0) || !std::isfinite(dt) || !finite(m.acceleration) ||
            !std::isfinite(m.yawRate) || !std::isfinite(m.compass) ||
            !finite({m.accelerationSigma, m.dvlSigma, m.depthSigma}) ||
            std::min({m.accelerationSigma, m.dvlSigma, m.depthSigma}) < 0 ||
            (useDvl && !finite(m.dvl)) || (useDepth && m.depthValid && !std::isfinite(m.depth)))
            return false;
        // Level vehicle. Compass and bottom-track innovations trim gyro and
        // acceleration biases. Never train the latter against water speed.
        yaw += (m.yawRate - gyroBias) * dt;
        double error = std::remainder(m.compass - yaw, 2 * std::acos(-1.0));
        yaw += .25 * error;
        gyroBias -= .02 * error / dt;
        Point predicted = velocity + rotate(m.acceleration - bias, yaw) * dt;
        if (useDvl) {
            Point innovation = rotate(m.dvl, yaw) - predicted;
            if (m.bottomLock)
                bias = bias - rotate(innovation, -yaw) * (.02 / dt);
            predicted = predicted + innovation * (m.bottomLock ? .8 : .2);
        }
        location = location + (velocity + predicted) * (.5 * dt);
        velocity = predicted;
        // Bound consistent drift between absolute fixes with a linear
        // envelope. Water tracking includes unresolved current.
        double previousSigma = velocitySigma;
        velocitySigma = useDvl ? m.dvlSigma + m.accelerationSigma * dt : velocitySigma + m.accelerationSigma * dt;
        double drift = .5 * (velocitySigma + previousSigma) * dt;
        uncertainty = uncertainty + Point{drift, drift, drift};
        if (useDepth && m.depthValid) {
            location.z = m.depth;
            uncertainty.z = m.depthSigma;
        }
        sampleTime = m.stamp;
        return true;
    }

    bool correct(double now, double stamp, uint64_t id, const Fix& fix)
    {
        if (!std::isfinite(now) || !std::isfinite(stamp) || stamp < 0 || stamp > now ||
            now - stamp > maxAge || stamp <= lastFix || id <= lastId)
            return false;
        lastId = id;
        lastFix = stamp;
        geometry = fix.valid && finite(fix.position) && finite(fix.sigma) &&
                   std::min({fix.sigma.x, fix.sigma.y, fix.sigma.z}) >= 0;
        if (!geometry)
            return false;
        // Replace the absolute position. Re-fusing a fix that used our
        // pressure measurement as an independent estimate would count it twice.
        location = fix.position + velocity * (now - stamp);
        uncertainty = fix.sigma;
        sampleTime = now;
        return true;
    }

    std::string clearance(double now, Point berth, double radius, double maxSpeed, double headingError = 0) const
    {
        if (!geometry || !finite(berth) || !finite(location) || !finite(uncertainty) ||
            !(radius > 0) || !std::isfinite(radius) || !(maxSpeed >= 0) || !std::isfinite(maxSpeed))
            return "geometry";
        if (!std::isfinite(now) || age(now) < 0 || age(now) > maxAge || maxSpeed * age(now) > radius / 3)
            return "age";
        if (!std::isfinite(headingError) || std::abs(headingError) > std::acos(-1.0) / 18)
            return "alignment";
        if (2.4 * norm(uncertainty) > radius / 3)
            return "uncertainty";
        if (distance(projectTo(now), berth) > radius / 3)
            return "position";
        return "clear";
    }
};

} // namespace inet::navigation
#endif
