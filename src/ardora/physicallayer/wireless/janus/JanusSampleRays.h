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

} // namespace inet::physicallayer
