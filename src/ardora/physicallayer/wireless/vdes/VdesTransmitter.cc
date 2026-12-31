// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/vdes/VdesTransmitter.h"

#include <algorithm>
#include <memory>
#include "ardora/physicallayer/wireless/vdes/VdesBaseband.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"
#include "ardora/physicallayer/wireless/vdes/VdesModeReq_m.h"

namespace inet::physicallayer {

Define_Module(VdesTransmitter);

W VdesTransmitter::link28BandPower(W total, Hz lower, Hz upper)
{
    if (!std::isfinite(lower.get()) || !std::isfinite(upper.get()) || lower > upper)
        throw cRuntimeError("Invalid Link 28 frequency interval");
    // M.2092-2 Table 10. Squaring the root-raised-cosine response
    // gives a raised cosine with a 27–45 kHz transition on each side.
    const auto integral = [](double frequency) {
        constexpr double chipRate = 72000, rollOff = 0.25;
        constexpr double flat = chipRate * (1 - rollOff) / 2;
        constexpr double width = chipRate * rollOff;
        const double offset = std::abs(frequency);
        const double x = std::clamp(offset - flat, 0.0, width);
        const double area = std::min(offset, flat) + (x + width / M_PI * std::sin(M_PI * x / width)) / 2;
        return std::copysign(area / chipRate, frequency);
    };
    return total * (integral(upper.get()) - integral(lower.get()));
}

const ITransmission *VdesTransmitter::createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const
{
    const auto request = packet->findTag<VdesModeReq>();
    const auto id = request ? request->getLinkId() : packet->peekAtFront<BytesChunk>(B(1))->getByte(0);
    const auto& mode = getVdesPhyMode(id);
    const auto band = packet->getTag<SignalBandReq>();
    const auto power = packet->getTag<SignalPowerReq>();
    if (packet->getDataLength() != B(mode.informationBytes + (request ? 0 : 1)) || band->getBandwidth() != mode.bandwidth)
        throw cRuntimeError("Packet size or bandwidth does not match VDES Link ID %u", static_cast<unsigned>(id));

    // A3-7.3 also applies to pre-encoded packets supplied by scripted peers.
    if (id == 4 && (request || packet->peekAtFront<BytesChunk>(B(2))->getByte(1) >> 4 != 2))
        throw cRuntimeError("Satellite ASM Link ID 4 requires a prefixed Message 2 broadcast");

    std::unique_ptr<VdesTransmissionBits> bits;
    const bool baseband = par("encodeBaseband").boolValue();
    if (baseband || par("encodeBits").boolValue())
        bits = std::make_unique<VdesTransmissionBits>(mode, packet->peekDataAsBytes()->getBytes(), !request);

    std::unique_ptr<VdesBaseband> symbols;
    if (baseband)
        symbols = std::make_unique<VdesBaseband>(mode, *bits, par("modulateRamp").boolValue());

    const auto duration = mode.getDuration();
    const auto mobility = radio->getAntenna()->getMobility();
    const auto position = mobility->getCurrentPosition();
    const auto orientation = mobility->getCurrentAngularPosition();
    auto analog = getAnalogModel()->createAnalogModel(SIMTIME_ZERO, SIMTIME_ZERO, duration,
        band->getCenterFrequency(), band->getBandwidth(), power->getPower());
    return new GenericTransmission(radio, packet, startTime, startTime + duration,
        SIMTIME_ZERO, SIMTIME_ZERO, duration, position, position, orientation, orientation,
        nullptr, bits.release(), symbols.release(), nullptr, analog);
}

} // namespace inet::physicallayer
