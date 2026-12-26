// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/mobility/single/OceanCurrentMobility.h"

#include <algorithm>
#include <cmath>

#include "inet/common/INETMath.h"

namespace inet {

Define_Module(OceanCurrentMobility);

void OceanCurrentMobility::initialize(int stage)
{
    MovingMobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        speed = par("speed").doubleValueInUnit("mps");
        rad heading = deg(std::fmod(par("initialMovementHeading").doubleValueInUnit("deg"), 360.0));
        rad elevation = deg(std::fmod(par("initialMovementElevation").doubleValueInUnit("deg"), 360.0));
        Coord direction = Quaternion(EulerAngles(heading, -elevation, rad(0))).rotate(Coord::X_AXIS);
        commandedVelocity = direction * speed;

        surfaceZ = par("surfaceZ").doubleValueInUnit("m");
        surfaceCurrentX = par("surfaceCurrentX").doubleValueInUnit("mps");
        surfaceCurrentY = par("surfaceCurrentY").doubleValueInUnit("mps");
        currentDecayDepth = par("currentDecayDepth").doubleValueInUnit("m");
        deepCurrentX = par("deepCurrentX").doubleValueInUnit("mps");
        deepCurrentY = par("deepCurrentY").doubleValueInUnit("mps");
        tidalAmplitudeX = par("tidalAmplitudeX").doubleValueInUnit("mps");
        tidalAmplitudeY = par("tidalAmplitudeY").doubleValueInUnit("mps");
        tidalPeriod = par("tidalPeriod").doubleValueInUnit("s");
        heaveAmplitude = par("heaveAmplitude").doubleValueInUnit("m");
        pitchAmplitude = par("pitchAmplitude").doubleValueInUnit("rad");
        double wavePeriod = par("wavePeriod").doubleValueInUnit("s");
        if (!std::isfinite(wavePeriod) || wavePeriod <= 0 ||
            !std::isfinite(heaveAmplitude) || heaveAmplitude < 0 ||
            !std::isfinite(pitchAmplitude) || pitchAmplitude < 0 || (pitchAmplitude > 0 && faceForward))
            throw cRuntimeError("Invalid buoy motion: use finite nonnegative amplitudes, positive period and faceForward=false for pitch");
        waveRate = 2 * M_PI / wavePeriod;

        if (!std::isfinite(currentDecayDepth) || currentDecayDepth <= 0.0)
            throw cRuntimeError("currentDecayDepth must be finite and positive");
        if (!std::isfinite(tidalPeriod) || tidalPeriod <= 0.0)
            throw cRuntimeError("tidalPeriod must be finite and positive");

        stationary = getMaxSpeed() == 0 && pitchAmplitude == 0;
    }
}

Coord OceanCurrentMobility::steadyCurrent(double depthMeters) const
{
    const double decay = std::exp(-std::max(0.0, depthMeters) / currentDecayDepth);
    return Coord(surfaceCurrentX * decay + deepCurrentX, surfaceCurrentY * decay + deepCurrentY, 0);
}

Coord OceanCurrentMobility::tidalCurrent(double phase) const
{
    return Coord(tidalAmplitudeX * std::sin(phase), tidalAmplitudeY * std::cos(phase), 0);
}

Coord OceanCurrentMobility::computeCurrentVelocity(double depthMeters, double timeSec) const
{
    return steadyCurrent(depthMeters) + tidalCurrent(2 * M_PI * timeSec / tidalPeriod);
}

double OceanCurrentMobility::getMaxSpeed() const
{
    const double maxCurrX = std::abs(surfaceCurrentX) + std::abs(deepCurrentX) + std::abs(tidalAmplitudeX);
    const double maxCurrY = std::abs(surfaceCurrentY) + std::abs(deepCurrentY) + std::abs(tidalAmplitudeY);
    return std::abs(speed) + std::hypot(maxCurrX, maxCurrY) + heaveAmplitude * waveRate;
}

void OceanCurrentMobility::setInitialPosition()
{
    // Display refresh can query a dynamically created module during initialization.
    lastUpdate = simTime();
    MovingMobilityBase::setInitialPosition();
    unfoldedPosition = lastPosition;
    // Report the inward velocity at a wall, but leave invalid starting
    // positions untouched for MobilityBase's subsequent validation.
    if (!isOutside())
        updateMotion();
    restingOrientation = lastOrientation;
    if (pitchAmplitude > 0)
        orient();
}

void OceanCurrentMobility::orient()
{
    if (pitchAmplitude == 0)
        MovingMobilityBase::orient();
    else {
        double pitch = pitchAmplitude * std::sin(waveRate * simTime().dbl());
        lastOrientation = restingOrientation * Quaternion(EulerAngles(rad(0), rad(pitch), rad(0)));
        // An offset antenna needs the angular velocity in the world frame.
        double rate = pitchAmplitude * waveRate * std::cos(waveRate * simTime().dbl());
        lastAngularVelocity = Quaternion(restingOrientation.rotate(Coord::Y_AXIS), rate);
    }
}

// Fold the whole track, including drift, so intermediate queries cannot reset a bounce.
static void reflectAxis(double lower, double upper, double& position, double& velocity)
{
    if (lower == upper) {
        position = lower;
        velocity = 0;
        return;
    }
    if (position < lower || position > upper) {
        if (!std::isfinite(lower) || !std::isfinite(upper)) {
            position = 2 * (position < lower ? lower : upper) - position;
            velocity = -velocity;
        }
        else {
            // With two walls, one round trip spans twice the distance between them.
            const double offset = std::remainder(position - lower, 2 * (upper - lower));
            position = lower + std::abs(offset);
            if (offset < 0)
                velocity = -velocity;
        }
    }
    if ((position == lower && velocity < 0) || (position == upper && velocity > 0))
        velocity = -velocity;
}

void OceanCurrentMobility::move()
{
    const double now = simTime().dbl();
    const double elapsed = (simTime() - lastUpdate).dbl();
    unfoldedPosition += (commandedVelocity + steadyCurrent(surfaceZ - lastPosition.z)) * elapsed;
    if (tidalAmplitudeX != 0 || tidalAmplitudeY != 0) {
        // The exact sinusoid integral uses the midpoint phase and avoids subtracting close cosines.
        const double rate = 2 * M_PI / tidalPeriod;
        const double halfPhase = rate * elapsed / 2;
        unfoldedPosition += tidalCurrent(rate * now - halfPhase) * (2 * std::sin(halfPhase) / rate);
    }
    unfoldedPosition.z += heaveAmplitude * (std::sin(waveRate * now) - std::sin(waveRate * lastUpdate.dbl()));

    updateMotion();
}

void OceanCurrentMobility::updateMotion()
{
    const double now = simTime().dbl();
    lastPosition = unfoldedPosition;
    double verticalSpeed = commandedVelocity.z + heaveAmplitude * waveRate * std::cos(waveRate * now);
    reflectAxis(constraintAreaMin.z, constraintAreaMax.z, lastPosition.z, verticalSpeed);
    lastVelocity = commandedVelocity + computeCurrentVelocity(surfaceZ - lastPosition.z, now);
    lastVelocity.z = verticalSpeed;
    reflectAxis(constraintAreaMin.x, constraintAreaMax.x, lastPosition.x, lastVelocity.x);
    reflectAxis(constraintAreaMin.y, constraintAreaMax.y, lastPosition.y, lastVelocity.y);
}

} // namespace inet
