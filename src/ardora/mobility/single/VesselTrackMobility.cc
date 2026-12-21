// SPDX-License-Identifier: LGPL-3.0-or-later
#include "inet/common/geometry/common/EquirectangularProjection.h"
#include "inet/mobility/single/GnssTrackMobility.h"

namespace inet {

class VesselTrackMobility : public GnssTrackMobility
{
  protected:
    void updateDisplayStringFromMobilityState() const override
    {
        GnssTrackMobility::updateDisplayStringFromMobilityState();
        if (!subjectModule || !par("updateDisplayStringIconRotation").boolValue() ||
            !dynamic_cast<const EquirectangularProjection *>(canvasProjection->getMapProjection()))
            return;
        auto self = const_cast<VesselTrackMobility *>(this);
        double speed = self->getCurrentVelocity().length();
        if (!std::isfinite(speed) || speed <= 0)
            return;
        auto forward = self->getCurrentAngularPosition().rotate(Coord(1, 0, 0));
        auto direction = canvasProjection->computeCanvasDirection(self->getCurrentPosition(), forward, CanvasProjection::DIRECTION_PROJECTED);
        double length = direction.getLength();
        if (std::isfinite(length) && length > 1e-9) {
            double degrees = math::rad2deg(std::atan2(direction.y, direction.x));
            subjectModule->getDisplayString().setTagArg("it", 0, std::to_string(degrees).c_str());
        }
    }
};

Define_Module(VesselTrackMobility);

} // namespace inet
