// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IMPORTEDACOUSTICARRIVAL_H
#define __INET_IMPORTEDACOUSTICARRIVAL_H

#include "ardora/physicallayer/wireless/acousticimport/AcousticChannelData.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet {
namespace physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Retains the selected dataset snapshot with the arrival times so attenuation uses the same path as
 * propagation.
 */
class ImportedAcousticArrival : public Arrival
{
    const AcousticChannelData *channelData;
    mutable AcousticChannelData::SnapshotSelection selection;

    static simtime_t getDelay(const AcousticChannelData::SnapshotSelection& selection)
    {
        if (const auto *borrowed = std::get_if<const AcousticChannelData::Snapshot *>(&selection))
            return (*borrowed)->delay;
        if (auto path = std::get_if<AcousticChannelData::SnapshotInterpolation>(&selection))
            return path->delay;
        return std::get<AcousticChannelData::Snapshot>(selection).delay;
    }

    ImportedAcousticArrival(AcousticChannelData::SnapshotSelection& selection, simtime_t delay,
            const AcousticChannelData *channelData, const ITransmission& transmission,
            const Coord& position, const Quaternion& orientation) :
        Arrival(delay, delay, transmission.getStartTime() + delay,
            transmission.getEndTime() + delay, transmission.getPreambleDuration(),
            transmission.getHeaderDuration(), transmission.getDataDuration(), position, position, orientation, orientation),
        channelData(channelData),
        selection(std::move(selection))
    {}

  public:
    ImportedAcousticArrival(AcousticChannelData::SnapshotSelection selection,
            const AcousticChannelData *channelData, const ITransmission& transmission,
            const Coord& position, const Quaternion& orientation) :
        ImportedAcousticArrival(selection, getDelay(selection), channelData, transmission, position, orientation)
    {}

    const AcousticChannelData *getChannelData() const { return channelData; }
    const AcousticChannelData::SnapshotInterpolation *getInterpolation() const
    {
        return std::get_if<AcousticChannelData::SnapshotInterpolation>(&selection);
    }

    const AcousticChannelData::Snapshot& getSnapshot() const
    {
        if (auto borrowed = std::get_if<const AcousticChannelData::Snapshot *>(&selection))
            return **borrowed;
        if (auto path = getInterpolation())
            selection = path->materialize();
        return std::get<AcousticChannelData::Snapshot>(selection);
    }
};

} // namespace physicallayer
} // namespace inet

#endif
