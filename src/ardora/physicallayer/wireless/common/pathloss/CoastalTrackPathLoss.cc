// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/common/pathloss/CoastalTrackPathLoss.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <string_view>

#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet::physicallayer {

Define_Module(CoastalTrackPathLoss);

static double number(const cXMLElement& element, const char *name)
{
    const char *value = element.getAttribute(name);
    if (!value)
        throw cRuntimeError("Missing coastal profile attribute '%s'", name);
    const char *end = value + std::strlen(value);
    double result;
    auto parsed = std::from_chars(value, end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(result))
        throw cRuntimeError("Invalid coastal profile attribute '%s'", name);
    return result;
}

void CoastalTrackPathLoss::initialize(int stage)
{
    Module::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto profile = par("profile").xmlValue();
        if (!profile)
            throw cRuntimeError("Missing coastal profile");
        loadProfile(*profile);
    }
}

void CoastalTrackPathLoss::loadProfile(const cXMLElement& profile)
{
    if (std::string_view(profile.getTagName()) != "coastalTrack" || profile.getAttributes().size() != 7)
        throw cRuntimeError("Expected coastalTrack geometry and frequency bounds");
    shore = Coord(number(profile, "shoreX"), number(profile, "shoreY"), number(profile, "shoreZ"));
    trackY = number(profile, "trackY");
    trackZ = number(profile, "trackZ");
    lowHz = number(profile, "lowHz");
    highHz = number(profile, "highHz");
    if (lowHz <= 0 || highHz <= lowHz)
        throw cRuntimeError("Coastal profile requires positive increasing frequencies");
    samples.clear();
    for (auto row = profile.getFirstChild(); row; row = row->getNextSibling()) {
        if (std::string_view(row->getTagName()) != "sample" || row->getFirstChild() || row->getAttributes().size() != 3)
            throw cRuntimeError("Expected coastal sample with x, lowDb and highDb");
        Sample sample{number(*row, "x"), number(*row, "lowDb"), number(*row, "highDb")};
        if (sample.lowDb < 0 || sample.highDb < 0 || (!samples.empty() && sample.x <= samples.back().x))
            throw cRuntimeError("Coastal samples require nonnegative loss and strictly increasing x");
        samples.push_back(sample);
    }
    if (samples.size() < 2 || !std::isfinite(samples.back().x - samples.front().x))
        throw cRuntimeError("Coastal profile requires at least two samples spanning a finite distance");
}

Ptr<const IReceptionPathLoss> CoastalTrackPathLoss::lookup(const Coord& transmitter, const Coord& receiver) const
{
    // Allow sub-micrometre roundoff from motion along the track in either direction.
    constexpr double tolerance = 1e-6;
    const bool fromShore = transmitter.distance(shore) <= tolerance;
    const bool toShore = receiver.distance(shore) <= tolerance;
    const auto& vessel = fromShore ? receiver : transmitter;
    const bool onTrack = std::abs(vessel.y - trackY) <= tolerance && std::abs(vessel.z - trackZ) <= tolerance &&
                         vessel.x >= samples.front().x - tolerance && vessel.x <= samples.back().x + tolerance;
    if (fromShore == toShore || !onTrack)
        throw cRuntimeError("Link outside the coastal profile geometry from %s to %s", transmitter.str().c_str(), receiver.str().c_str());
    double x = std::clamp(vessel.x, samples.front().x, samples.back().x);
    auto right = std::lower_bound(samples.begin() + 1, samples.end(), x, [](const Sample& s, double x) { return s.x < x; });
    const auto& left = *(right - 1);
    double fraction = (x - left.x) / (right->x - left.x);
    return makeShared<ReceptionPathLoss>(lowHz, highHz, left.lowDb + fraction * (right->lowDb - left.lowDb),
                                         left.highDb + fraction * (right->highDb - left.highDb));
}

Ptr<const IReceptionPathLoss> CoastalTrackPathLoss::computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const
{
    // The AIS transmitter and listening radios share a mobility module.
    // As in free space, the zero-length local path has unit gain.
    auto transmitterRadio = transmission->getTransmitterRadio();
    if (transmitterRadio && transmitterRadio->getAntenna()->getMobility() == receiverRadio->getAntenna()->getMobility())
        return makeShared<ReceptionPathLoss>(lowHz, highHz, 0, 0);
    return lookup(transmission->getStartPosition(), arrival->getStartPosition());
}

CoastalTrackPathLoss::ReceptionPathLoss::ReceptionPathLoss(double lowHz, double highHz, double lowDb, double highDb) :
    lowHz(lowHz), highHz(highHz), lowDb(lowDb), highDb(highDb)
{
}

double CoastalTrackPathLoss::ReceptionPathLoss::computePathLoss(Hz frequency) const
{
    if (!(frequency.get() >= lowHz && frequency.get() <= highHz))
        throw cRuntimeError("Frequency outside the coastal profile band");
    double fraction = (frequency.get() - lowHz) / (highHz - lowHz);
    return std::pow(10.0, -(lowDb + fraction * (highDb - lowDb)) / 10);
}

std::ostream& CoastalTrackPathLoss::ReceptionPathLoss::printToStream(std::ostream& stream, int level, int evFlags) const
{
    return stream << "Coastal reception loss " << lowDb << " dB at " << lowHz << " Hz, " << highDb << " dB at " << highHz << " Hz";
}

std::ostream& CoastalTrackPathLoss::printToStream(std::ostream& stream, int level, int evFlags) const
{
    return stream << "CoastalTrackPathLoss";
}

} // namespace inet::physicallayer
