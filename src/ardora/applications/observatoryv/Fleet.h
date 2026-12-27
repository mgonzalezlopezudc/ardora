// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace obv {
// This is a coarse, deterministic fleet abstraction, not a vehicle simulator.
struct Vehicle {
    double x = 0, y = 0, vx = 0, vy = 0;
    bool available = true;
    double energy = 10000000, uncertainty = 1;
    int task = -1, dock = -1, failedUntil = -1, leaseUntil = 0;
};

struct Fleet {
    std::array<Vehicle, 16> vehicles{};
    // Contact snapshots at 0 and 120 s, with the velocity of the following segment.
    std::array<std::array<Vehicle,16>,2> contacts{};
    int dispatches = 0, recoveries = 0;
    double joules = 0, minimum = std::numeric_limits<double>::infinity();

  private:
    int seed_, lastTick_ = -1;
    std::array<int, 16> dockOwner_{};
    std::array<double, 16> estimateX_{}, estimateY_{};
    std::array<int, 16> previousUrgency_{};
    static constexpr double dt = 120, maxSpeed = .6, acceleration = .003;
    static double cx(int i) { return 300. * (i % 8); }
    static double cy(int i) { return 300. * (i / 8); }
    static double dockX(int i) { return cx(i) - 100; }
    static double dockY(int i) { return cy(i) - 100; }
    static double dist(double x, double y) { return std::hypot(x, y); }
    static void limit(double& x, double& y, double maximum) {
        double n = dist(x, y);
        if (n > maximum) { x *= maximum / n; y *= maximum / n; }
    }
  public:
    // Minimum separation of two linear substep segments, including endpoints.
    static double separation(double x, double y, double dx, double dy) {
        double d2 = dx * dx + dy * dy;
        double t = d2 ? std::clamp(-(x * dx + y * dy) / d2, 0., 1.) : 0.;
        return dist(x + t * dx, y + t * dy);
    }

    explicit Fleet(int seed) : seed_(seed) {
        dockOwner_.fill(-1);
        for (int i = 0; i < 16; ++i) {
            vehicles[i].x = cx(i);
            vehicles[i].y = cy(i);
            vehicles[i].task = i;
            vehicles[i].energy = 6000000 + 250000 * i;
            estimateX_[i] = vehicles[i].x; estimateY_[i] = vehicles[i].y;
        }
        minimum = 300;
    }

    void step(int tick, const std::array<int, 16>& urgency, bool adaptive) {
        if (tick != lastTick_ + 1)
            throw std::invalid_argument("Fleet ticks must be consecutive and zero based");
        lastTick_ = tick;
        // A two-tick communications/actuator outage is injected every 30 days.
        if (tick > 0 && tick % 2160 == 0) {
            int id = static_cast<int>((static_cast<unsigned>(seed_) + static_cast<unsigned>(tick / 2160)) % 16);
            auto& v = vehicles[id];
            v.failedUntil = tick + 2;
            if (v.dock >= 0) { dockOwner_[v.dock] = -1; v.dock = -1; }
        }
        for (auto& v : vehicles) {
            if (v.failedUntil == tick) { ++recoveries; v.failedUntil = -1; }
            v.available = v.failedUntil < 0 && v.dock < 0 && v.energy > 0;
        }
        // Reserve the nearest free dock below 25%; release at 90%. One
        // reservation per dock and one per vehicle; acquisition is deterministic.
        int chargingReservations = 0;
        for (const auto& v : vehicles) chargingReservations += v.dock >= 0;
        for (auto& v : vehicles) {
            if (v.dock >= 0 && v.energy >= 9000000) {
                dockOwner_[v.dock] = -1; v.dock = -1; v.available = true; --chargingReservations;
            }
            if (v.available && v.energy < 2500000 && chargingReservations < 2) {
                int best = -1; double cost = std::numeric_limits<double>::infinity();
                for (int d = 0; d < 16; ++d) if (dockOwner_[d] < 0) {
                    double c = dist(v.x - dockX(d), v.y - dockY(d));
                    if (c < cost) { cost = c; best = d; }
                }
                if (best >= 0) { v.dock = best; dockOwner_[best] = static_cast<int>(&v - vehicles.data()); v.available = false; ++chargingReservations; }
            }
        }
        // A shared arbitration approximation to distributed bids: each bid
        // uses the last delivered position estimate (one tick old), and a
        // deterministic subset is lost. Existing leases last two ticks; a
        // failed or charging owner immediately releases its task.
        std::array<bool, 16> used{}, awarded{};
        std::array<int, 16> oldTask{};
        for (int i = 0; i < 16; ++i) oldTask[i] = vehicles[i].task;
        if (!adaptive) {
            for (int i = 0; i < 16; ++i) {
                vehicles[i].task = vehicles[i].available ? i : -1;
                awarded[i] = vehicles[i].available;
            }
        }
        else {
            for (int i = 0; i < 16; ++i) {
                auto& v = vehicles[i];
                if (v.available && v.task >= 0 && v.leaseUntil > tick && !awarded[v.task]) {
                    used[i] = true; awarded[v.task] = true;
                }
                else v.task = -1;
            }
            std::array<int, 16> order{};
            for (int i = 0; i < 16; ++i) order[i] = i;
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return urgency[a] > urgency[b]; });
            for (int s : order) if (!awarded[s]) {
                int best = -1; double score = std::numeric_limits<double>::infinity();
                for (int i = 0; i < 16; ++i) if (!used[i] && vehicles[i].available) {
                    if (i != s && (tick + i * 7 + s * 11) % 29 == 0) continue;
                    // A fixed home sector bounds diversion and keeps coverage local.
                    double homeDistance = dist(cx(i) - cx(s), cy(i) - cy(s));
                    if (homeDistance > 301) continue;
                    const auto& v = vehicles[i];
                    double c = dist(estimateX_[i] - cx(s), estimateY_[i] - cy(s)) + 15 * v.uncertainty + 3 * homeDistance;
                    if (c < score) { score = c; best = i; }
                }
                if (best >= 0) {
                    auto& v = vehicles[best]; used[best] = true; awarded[s] = true;
                    if (oldTask[best] != s) ++dispatches;
                    v.task = s; v.leaseUntil = tick + 2;
                }
            }
        }
        for (int s = 0; s < 16; ++s) {
            if (adaptive && awarded[s] && urgency[s] > 0 && previousUrgency_[s] <= 0) ++dispatches;
            previousUrgency_[s] = urgency[s];
        }
        // Publish the pre-motion state for the next epoch's delayed bids.
        for (int i = 0; i < 16; ++i) { estimateX_[i] = vehicles[i].x; estimateY_[i] = vehicles[i].y; }
        for (int sub = 0; sub < 10; ++sub) {
            std::array<double, 16> nx{}, ny{}, nvx{}, nvy{};
            for (int i = 0; i < 16; ++i) {
                auto& v = vehicles[i];
                bool failed = v.failedUntil >= 0 || v.energy <= 0;
                int target = v.dock >= 0 ? v.dock : v.task;
                double tx = v.x, ty = v.y;
                if (target >= 0) {
                    tx = v.dock >= 0 ? dockX(target) : cx(target);
                    ty = v.dock >= 0 ? dockY(target) : cy(target);
                }
                if (v.dock < 0 && target >= 0 && target != i) {
                    tx = (tx + cx(i)) / 2; ty = (ty + cy(i)) / 2;
                }
                // Urgent events move the service point within its sector.
                if (v.dock < 0 && target >= 0 && target == i && adaptive && urgency[target] > 0) {
                    tx += (target % 2 ? -70 : 70);
                    ty += (target / 2 % 2 ? -45 : 45);
                }
                bool docked = v.dock >= 0 && dist(tx - v.x, ty - v.y) < 5 && dist(v.vx, v.vy) < .05;
                double dx = tx - v.x, dy = ty - v.y;
                double desiredX = dx / dt, desiredY = dy / dt;
                limit(desiredX, desiredY, maxSpeed);
                if (failed || docked) desiredX = desiredY = 0;
                double ax = desiredX - v.vx, ay = desiredY - v.vy;
                limit(ax, ay, acceleration * dt);
                nvx[i] = v.vx + ax; nvy[i] = v.vy + ay;
                nx[i] = v.x + nvx[i] * dt; ny[i] = v.y + nvy[i] * dt;
                // Abstract fixed hazard, 12 m radius, at (+120,+120) of
                // each sector. Reject unsafe substeps and hold position.
                for (int h = 0; h < 16; ++h) {
                    if (separation(v.x - (cx(h) + 120), v.y - (cy(h) + 120), nx[i] - v.x, ny[i] - v.y) < 20) {
                        nx[i] = v.x; ny[i] = v.y; nvx[i] = nvy[i] = 0; break;
                    }
                }
            }
            // Resolve predicted conflicts conservatively: both vehicles hold.
            // Repeat since stopping one can alter another pair's prediction.
            for (int pass = 0; pass < 16; ++pass) {
                bool changed = false;
                for (int i = 0; i < 16; ++i) for (int j = 0; j < i; ++j) {
                    double d = separation(vehicles[i].x - vehicles[j].x, vehicles[i].y - vehicles[j].y,
                                          nx[i] - vehicles[i].x - nx[j] + vehicles[j].x,
                                          ny[i] - vehicles[i].y - ny[j] + vehicles[j].y);
                    if (d < 20 && (nx[i] != vehicles[i].x || ny[i] != vehicles[i].y || nx[j] != vehicles[j].x || ny[j] != vehicles[j].y)) {
                        nx[i] = vehicles[i].x; ny[i] = vehicles[i].y; nvx[i] = nvy[i] = 0;
                        nx[j] = vehicles[j].x; ny[j] = vehicles[j].y; nvx[j] = nvy[j] = 0; changed = true;
                    }
                }
                if (!changed) break;
            }
            for (int i = 0; i < 16; ++i) for (int j = 0; j < i; ++j)
                minimum = std::min(minimum, separation(vehicles[i].x - vehicles[j].x, vehicles[i].y - vehicles[j].y,
                    nx[i] - vehicles[i].x - nx[j] + vehicles[j].x, ny[i] - vehicles[i].y - ny[j] + vehicles[j].y));
            for (int i = 0; i < 16; ++i) {
                auto& v = vehicles[i];
                if (sub < 2) {
                    auto& snapshot = contacts[sub][i];
                    snapshot = v;
                    snapshot.vx = nvx[i];
                    snapshot.vy = nvy[i];
                }
                double speed = dist(nvx[i], nvy[i]);
                double load = (10 + 35 * speed * speed) * dt;
                double consumed = std::min(v.energy, load);
                joules += consumed; v.energy -= consumed;
                v.x = nx[i]; v.y = ny[i]; v.vx = nvx[i]; v.vy = nvy[i];
                if (v.dock >= 0 && dist(v.x - dockX(v.dock), v.y - dockY(v.dock)) < 5 && speed < .05)
                    v.energy = std::min(10000000., v.energy + 250 * dt);
            }
            // All peers must refer to the same substep boundary.
            for (int i = 0; i < 16; ++i) {
                auto& v = vehicles[i];
                bool peer = false;
                for (int j = 0; j < 16; ++j) if (i != j && vehicles[j].available && dist(v.x - vehicles[j].x, v.y - vehicles[j].y) < 450) peer = true;
                v.uncertainty = std::clamp(v.uncertainty + (peer ? -.02 : .01), .5, 5.);
            }
        }
    }
};
} // namespace obv
