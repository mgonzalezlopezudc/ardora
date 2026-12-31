// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/janus/JanusTransmitter.h"

#include "ardora/physicallayer/wireless/janus/JanusSymbols.h"
#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "ardora/linklayer/janus/JanusHeaderSerializer.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"

namespace inet::physicallayer {

Define_Module(JanusTransmitter);

void JanusTransmitter::initialize(int stage)
{
    TransmitterBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        Hz bandwidth(par("bandwidth"));
        if (!std::isfinite(bandwidth.get()) || bandwidth <= Hz(0))
            throw cRuntimeError("JANUS transmitter bandwidth must be finite and positive");
        if (getParentModule()->hasPar("chipMultiplier"))
            chipMultiplier = janus::checkedChipMultiplier(getParentModule()->par("chipMultiplier"));
        preambleDuration = chipMultiplier * janus::janusChipDuration(bandwidth, janus::preambleChips);
        dataDuration = chipMultiplier * janus::janusChipDuration(bandwidth, janus::encodedDataChips);
    }
}

const ITransmissionSymbolModel *JanusTransmitter::createSymbols(const IRadio *radio, const Packet *packet) const
{
    const auto bytes = packet->peekDataAsBytes();
    const double rate = janus::preambleChips / preambleDuration.dbl();
    const auto velocity = radio->getAntenna()->getMobility()->getCurrentVelocity();
    const bool encoded = packet->getTag<PacketProtocolTag>()->getProtocol() == &janus::janusToneProtocol;
    if (par("referenceV3").boolValue()) {
        if (encoded || bytes->getBytes().size() < 8 || (bytes->getBytes()[0] >> 4) != 3)
            throw cRuntimeError("JANUS reference v3 framing requires a version 3 packet");
        const auto tones = bytes->getBytes().size() == 8 ? janus::encodeJanusV3BaselineTones(bytes->getBytes()) :
                janus::encodeJanusV3Tones(bytes->getBytes());
        return new JanusSymbols(tones, rate, par("tukeyWindow"), velocity);
    }
    return new JanusSymbols(encoded ? bytes->getBytes() : janus::encodeJanusTones(bytes->getBytes()),
            rate, par("tukeyWindow"), velocity);
}

const ITransmission *JanusTransmitter::createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const
{
    W power(NaN);
    if (auto request = packet->findTag<janus::JanusReductionReq>()) {
        const W nominal(getSubmodule("analogModel")->par("power"));
        power = nominal * std::pow(10.0, -request->getReductionDb() / 10.0);
    }
    const auto mobility = radio->getAntenna()->getMobility();
    const auto position = mobility->getCurrentPosition();
    const auto orientation = mobility->getCurrentAngularPosition();
    if (auto tone = packet->findTag<janus::JanusWakeToneReq>()) {
        if (tone->getIndex() < 0 || tone->getIndex() > 2)
            throw cRuntimeError("Invalid JANUS wake tone index");
        const Hz bandwidth(par("bandwidth"));
        const Hz center(getParentModule()->par("centerFrequency"));
        const auto frequency = center + bandwidth * ((tone->getIndex() - 1) / 2.0);
        const auto duration = janus::janusChipDuration(bandwidth, 4);
        auto analog = getAnalogModel()->createAnalogModel(SIMTIME_ZERO, SIMTIME_ZERO, duration,
            frequency, bandwidth / 26.0, power);
        return new GenericTransmission(radio, packet, startTime, startTime + duration,
            SIMTIME_ZERO, SIMTIME_ZERO, duration, position, position, orientation, orientation,
            nullptr, nullptr, nullptr, nullptr, analog);
    }
    auto protocol = packet->findTag<PacketProtocolTag>();
    if (protocol && protocol->getProtocol() == &janus::janusToneProtocol) {
        const auto chips = packet->getDataLength().get<B>();
        if (chips < janus::baselineChips + 64 || chips > janus::baselineChips + 481 * 16 ||
            chips % 16 || packet->getDataLength() != B(chips))
            throw cRuntimeError("Invalid JANUS cargo chip count");
        const auto data = chipMultiplier * janus::janusChipDuration(Hz(par("bandwidth")), chips - janus::preambleChips);
        std::unique_ptr<const ITransmissionAnalogModel> analog(getAnalogModel()->createAnalogModel(
            preambleDuration, SIMTIME_ZERO, data, Hz(NaN), Hz(NaN), power));
        return new GenericTransmission(radio, packet, startTime, startTime + preambleDuration + data,
            preambleDuration, SIMTIME_ZERO, data, position, position, orientation, orientation,
            nullptr, nullptr, createSymbols(radio, packet), nullptr, analog.release());
    }
    if (par("referenceV3").boolValue() && protocol && protocol->getProtocol() == &janus::janusProtocol && packet->getDataLength() > B(8)) {
        const auto bytes = packet->peekDataAsBytes()->getBytes();
        const int length = janus::janusV3CargoSize(bytes);
        if (length <= 0 || bytes.size() != size_t(8 + length))
            throw cRuntimeError("Invalid JANUS v3 class 016-00 cargo length");
        const auto data = chipMultiplier * janus::janusChipDuration(Hz(par("bandwidth")), janus::encodedDataChips + 16 * (length + 1));
        std::unique_ptr<const ITransmissionAnalogModel> analog(getAnalogModel()->createAnalogModel(
            preambleDuration, SIMTIME_ZERO, data, Hz(NaN), Hz(NaN), power));
        return new GenericTransmission(radio, packet, startTime, startTime + preambleDuration + data,
            preambleDuration, SIMTIME_ZERO, data, position, position, orientation, orientation,
            nullptr, nullptr, createSymbols(radio, packet), nullptr, analog.release());
    }
    if (packet->getDataLength() != b(64) || protocol == nullptr || protocol->getProtocol() != &janus::janusProtocol)
        throw cRuntimeError("JANUS transmitter requires a tagged 64-bit baseline packet");
    auto header = janus::decodeJanusHeader(*packet);
    if (!header || (header->getVersion() != janus::janusPacketVersion && header->getVersion() != 3))
        throw cRuntimeError("JANUS transmitter requires packet version 3 or %d", janus::janusPacketVersion);
    std::unique_ptr<const ITransmissionAnalogModel> analog(getAnalogModel()->createAnalogModel(
        preambleDuration, SIMTIME_ZERO, dataDuration, Hz(NaN), Hz(NaN), power));
    return createBaselineTransmission(radio, packet, startTime, position, orientation, std::move(analog));
}

const ITransmission *JanusTransmitter::createBaselineTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime,
        const Coord& position, const Quaternion& orientation, std::unique_ptr<const ITransmissionAnalogModel> analog) const
{
    return new GenericTransmission(radio, packet, startTime, startTime + preambleDuration + dataDuration,
        preambleDuration, SIMTIME_ZERO, dataDuration, position, position, orientation, orientation,
        nullptr, nullptr, createSymbols(radio, packet), nullptr, analog.release());
}

} // namespace inet::physicallayer
