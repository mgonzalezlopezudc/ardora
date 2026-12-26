// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_COASTALTRACKPATHLOSS_H
#define __ARDORA_COASTALTRACKPATHLOSS_H

#include <vector>

#include "inet/common/Module.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IPathLoss.h"

namespace inet::physicallayer {

/** @ingroup maritime_surface
 * Reciprocal loss between one shore antenna and a sampled straight track.
 */
class INET_API CoastalTrackPathLoss : public Module, public IPathLoss
{
  protected:
    struct Sample {
        double x;
        double lowDb;
        double highDb;
    };

    class ReceptionPathLoss : public IReceptionPathLoss
    {
        double lowHz, highHz;
        double lowDb, highDb;

      public:
        ReceptionPathLoss(double lowHz, double highHz, double lowDb, double highDb);
        double computePathLoss(Hz frequency) const override;
        std::ostream& printToStream(std::ostream& stream, int level, int evFlags = 0) const override;
    };

    Coord shore;
    double trackY, trackZ;
    double lowHz, highHz;
    std::vector<Sample> samples;

    void initialize(int stage) override;
    void loadProfile(const cXMLElement& profile);
    Ptr<const IReceptionPathLoss> lookup(const Coord& transmitter, const Coord& receiver) const;

  public:
    Ptr<const IReceptionPathLoss> computeReceptionPathLoss(const IRadio *receiverRadio, const ITransmission *transmission,
                                                          const IArrival *arrival) const override;
    double computeDistancePathLoss(mps propagationSpeed, Hz frequency, m distance) const override { return NaN; }
    m computeRange(mps propagationSpeed, Hz frequency, double loss) const override { return m(NaN); }
    std::ostream& printToStream(std::ostream& stream, int level, int evFlags = 0) const override;
};

} // namespace inet::physicallayer

#endif
