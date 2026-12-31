// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <omnetpp.h>
#include "inet/common/geometry/common/Coord.h"

namespace inet::physicallayer {

using JanusCurve = std::vector<std::pair<double, double>>;

// Deliberately reject extrapolation: a table must cover the modeled band/depth.
inline double janusInterpolate(const JanusCurve& curve, double x)
{
    if (curve.empty() || !std::isfinite(x) || x < curve.front().first || x > curve.back().first)
        throw omnetpp::cRuntimeError("JANUS broadband table does not cover requested coordinate");
    auto hi = std::lower_bound(curve.begin(), curve.end(), x,
            [](const auto& p, double v) { return p.first < v; });
    if (hi == curve.begin() || hi->first == x)
        return hi->second;
    auto lo = hi - 1;
    return lo->second + (hi->second - lo->second) * ((x - lo->first) / (hi->first - lo->first));
}

inline std::vector<std::vector<double>> janusReadTable(const char *file, const char *header, int columns)
{
    std::ifstream in(file);
    std::string line;
    if (!in || !std::getline(in, line) || (line != header && line != std::string(header) + "\r"))
        throw omnetpp::cRuntimeError("Invalid JANUS broadband table header in '%s'", file);
    std::vector<std::vector<double>> rows;
    while (std::getline(in, line)) {
        std::istringstream parser(line);
        std::vector<double> row;
        for (int i = 0; i < columns; ++i) {
            double value;
            if (!(parser >> value) || !std::isfinite(value))
                throw omnetpp::cRuntimeError("Invalid JANUS broadband table row in '%s'", file);
            row.push_back(value);
            if (i + 1 < columns) {
                char comma;
                if (!(parser >> comma) || comma != ',')
                    throw omnetpp::cRuntimeError("Invalid JANUS broadband table row in '%s'", file);
            }
        }
        parser >> std::ws;
        if (!parser.eof() || rows.size() >= 4096)
            throw omnetpp::cRuntimeError("Invalid or oversized JANUS broadband table '%s'", file);
        rows.push_back(std::move(row));
    }
    if (in.bad() || rows.empty())
        throw omnetpp::cRuntimeError("Empty or unreadable JANUS broadband table '%s'", file);
    return rows;
}

inline JanusCurve janusReadCurve(const char *file, const char *header, bool speed)
{
    JanusCurve curve;
    for (const auto& row : janusReadTable(file, header, 2)) {
        if (row[0] < 0 || (speed ? row[1] <= 0 : row[1] < 0) ||
                (!curve.empty() && row[0] <= curve.back().first))
            throw omnetpp::cRuntimeError("Invalid JANUS broadband curve '%s'", file);
        curve.emplace_back(row[0], row[1]);
    }
    return curve;
}

// Straight-line travel time through a depth-dependent speed field. z=0 is
// the surface; positive depth is -z. This does not model refracted rays.
inline double janusProfileDelay(const Coord& source, const Coord& receiver, const JanusCurve& profile)
{
    const double range = (receiver - source).length();
    if (!std::isfinite(range))
        throw omnetpp::cRuntimeError("Invalid JANUS profile geometry");
    // Verify endpoints too, since midpoint quadrature does not sample them.
    janusInterpolate(profile, -source.z);
    janusInterpolate(profile, -receiver.z);
    double slowness = 0;
    for (int i = 0; i < 1024; ++i) {
        const double f = (i + 0.5) / 1024;
        slowness += 1 / janusInterpolate(profile, -(source.z + f * (receiver.z - source.z)));
    }
    return range * slowness / 1024;
}

struct JanusImportedRay { double delay; JanusCurve gain; };
inline std::vector<JanusImportedRay> janusReadRays(const char *file)
{
    std::vector<JanusImportedRay> rays;
    for (const auto& row : janusReadTable(file, "delay_s,frequency_hz,gain", 3)) {
        if (row[0] < 0 || row[1] <= 0 || std::abs(row[2]) > 1e6)
            throw omnetpp::cRuntimeError("Invalid JANUS imported ray '%s'", file);
        if (rays.empty() || row[0] != rays.back().delay) {
            if (!rays.empty() && row[0] <= rays.back().delay)
                throw omnetpp::cRuntimeError("JANUS imported ray delays must increase");
            rays.push_back({row[0], {}});
        }
        auto& curve = rays.back().gain;
        if (!curve.empty() && row[1] <= curve.back().first)
            throw omnetpp::cRuntimeError("JANUS imported ray frequencies must increase");
        curve.emplace_back(row[1], row[2]);
    }
    return rays;
}

} // namespace inet::physicallayer
