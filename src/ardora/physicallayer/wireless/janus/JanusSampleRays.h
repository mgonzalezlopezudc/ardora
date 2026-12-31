// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <cmath>
#include "inet/common/geometry/common/Coord.h"

namespace inet::physicallayer {

// A frozen-direction approximation: the leading-edge range and endpoint
// radial velocities are evaluated at emission. The resulting affine mapping
// evolves each path's delay throughout the frame.
struct JanusRayTiming {
    double delay;
    double scale;
    double range;
};

inline JanusRayTiming janusRayTiming(const Coord& source, const Coord& receiver,
        const Coord& sourceVelocity, const Coord& receiverVelocity, double speed)
{
    auto direction = receiver - source;
    const double range = direction.length();
    if (!std::isfinite(speed) || speed <= 0 || !std::isfinite(range))
        throw cRuntimeError("Invalid JANUS ray geometry or propagation speed");
    if (range > 0)
        direction.normalize();
    const double vs = sourceVelocity * direction;
    const double vr = receiverVelocity * direction;
    if (!std::isfinite(vs) || !std::isfinite(vr) || !(std::abs(vs) < speed && std::abs(vr) < speed))
        throw cRuntimeError("JANUS ray requires finite subsonic radial velocities");
    return {range / (speed - vr), (speed - vr) / (speed - vs), range};
}

inline JanusRayTiming janusSurfaceRayTiming(const Coord& source, const Coord& receiver,
        const Coord& sourceVelocity, const Coord& receiverVelocity, double speed, double surfaceHeight, double verticalSpeed = 0)
{
    if (!std::isfinite(surfaceHeight) || source.z > surfaceHeight || receiver.z > surfaceHeight)
        throw cRuntimeError("JANUS surface reflection requires endpoints at or below the surface");
    auto image = source;
    auto imageVelocity = sourceVelocity;
    image.z = 2 * surfaceHeight - source.z;
    imageVelocity.z = 2 * verticalSpeed - sourceVelocity.z;
    return janusRayTiming(image, receiver, imageVelocity, receiverVelocity, speed);
}

// Solve the moving-endpoint image geometry at one emission time. For a
// surface ray the image height is evaluated at the specular bounce time.
// This is a geometric approximation, not a rough-surface scattering model.
struct JanusMovingRay {
    double arrival;
    double range;
};

inline JanusMovingRay janusMovingRay(const Coord& source, const Coord& receiver,
        const Coord& sourceVelocity, const Coord& receiverVelocity,
        const Coord& sourceAcceleration, const Coord& receiverAcceleration,
        double speed, double emission, double absoluteStart, int boundary,
        double height, double amplitude, double omega)
{
    auto position = [](const Coord& p, const Coord& v, const Coord& a, double t) {
        return p + v * t + a * (0.5 * t * t);
    };
    if (!(speed > 0) || !std::isfinite(speed) || emission < 0 || !std::isfinite(emission))
        throw cRuntimeError("Invalid JANUS moving ray parameters");
    const auto src = position(source, sourceVelocity, sourceAcceleration, emission);
    double arrival = emission + (receiver - src).length() / speed;
    double bounce = emission;
    double range = 0;
    for (int i = 0; i < 100; ++i) {
        const auto dst = position(receiver, receiverVelocity, receiverAcceleration, arrival);
        if ((sourceVelocity + sourceAcceleration * emission).length() >= speed ||
                (receiverVelocity + receiverAcceleration * arrival).length() >= speed)
            throw cRuntimeError("JANUS moving ray requires subsonic endpoints");
        const double h = height + (boundary == 1 ? amplitude * std::sin(omega * (absoluteStart + bounce)) : 0);
        if (boundary && ((boundary == 1 && (src.z > h || dst.z > h)) ||
                (boundary == -1 && (src.z < h || dst.z < h))))
            throw cRuntimeError("JANUS moving ray endpoints cross a boundary");
        auto image = src;
        if (boundary)
            image.z = 2 * h - src.z;
        range = (dst - image).length();
        const double nextArrival = emission + range / speed;
        const double fraction = boundary && (std::abs(h - src.z) + std::abs(h - dst.z)) > 0 ? std::abs(h - src.z) /
                (std::abs(h - src.z) + std::abs(h - dst.z)) : 0;
        const double nextBounce = emission + (nextArrival - emission) * fraction;
        if (!std::isfinite(nextArrival) || !std::isfinite(nextBounce))
            throw cRuntimeError("Invalid JANUS moving ray geometry");
        if (std::abs(nextArrival - arrival) < 1e-12 && std::abs(nextBounce - bounce) < 1e-12)
            return {nextArrival, range};
        arrival = nextArrival;
        bounce = nextBounce;
    }
    throw cRuntimeError("JANUS moving ray geometry did not converge");
}

} // namespace inet::physicallayer
