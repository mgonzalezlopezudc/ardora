// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/mobility/single/MarineTraceMobility.h"

namespace inet {

Define_Module(MarineTraceMobility);

void MarineTraceMobility::startSegment()
{
    setTargetPosition();
    lastVelocity = stationary ? Coord::ZERO : (targetPosition - lastPosition) / (nextChange - simTime()).dbl();
}

void MarineTraceMobility::initializePosition()
{
    // INET reads the line and advances currentLine for each target. Consume
    // the initial point before calculating velocity to avoid a zero duration.
    setTargetPosition();
    lastPosition = targetPosition;
    checkPosition();
    if (nextChange == simTime()) {
        initialUpdatePending = !is3D;
        startSegment();
    }
    else
        lastVelocity = Coord::ZERO;
    lastUpdate = simTime();
    emitMobilityStateChangedSignal();
    if (initialUpdatePending)
        scheduleAt(simTime(), moveTimer);
    else
        scheduleUpdate();
}

void MarineTraceMobility::handleSelfMessage(cMessage *message)
{
    if (!initialUpdatePending)
        return BonnMotionMobility::handleSelfMessage(message);
    // Retain the time-zero orientation notification of 2D traces.
    initialUpdatePending = false;
    orient();
    emitMobilityStateChangedSignal();
    scheduleUpdate();
}

void MarineTraceMobility::move()
{
    if (simTime() == nextChange) {
        lastPosition = targetPosition;
        startSegment();
        raiseErrorIfOutside();
    }
    else
        BonnMotionMobility::move();
}

} // namespace inet
