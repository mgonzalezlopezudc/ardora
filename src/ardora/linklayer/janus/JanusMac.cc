// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/janus/JanusMac.h"

#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "ardora/linklayer/janus/JanusExperiment.h"
#include "ardora/linklayer/janus/JanusAnnexD.h"
#include "ardora/linklayer/janus/JanusHeaderSerializer.h"
#include "ardora/linklayer/janus/JanusIntervals.h"
#include "ardora/linklayer/janus/JanusEmergencyReq_m.h"
#include "ardora/linklayer/janus/JanusScheduleReq_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "ardora/physicallayer/wireless/janus/JanusChannelObservation.h"
#include "ardora/physicallayer/wireless/janus/JanusCargo.h"
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

using namespace physicallayer;
using namespace units::values;

namespace {
constexpr uint64_t observationMask = (1ULL << 26) - 1;

// Reference v3 class 016-00 cargo is raw and has no independent CRC.
// Its indexed length and baseline CRC must agree with the complete packet.
Ptr<const JanusHeader> validateV3RawCargo(const Packet& packet)
{
    const auto protocol = packet.findTag<PacketProtocolTag>();
    if (packet.hasBitError() || !protocol || protocol->getProtocol() != &janusProtocol ||
        packet.getDataLength() <= B(8) || packet.getDataLength() != B(packet.getDataLength().get<B>()))
        return nullptr;
    try {
        const auto bytes = packet.peekDataAsBytes()->getBytes();
        const int length = janusV3CargoSize(bytes);
        if (length <= 0 || bytes.size() != size_t(8 + length))
            return nullptr;
        auto header = packet.peekAtFront<JanusHeader>(b(64));
        return header->getScheduleFlag() ? nullptr : header;
    }
    catch (const cRuntimeError&) {
        return nullptr;
    }
}
}

Define_Module(JanusMac);

simsignal_t JanusMac::channelPowerSignal = registerSignal("channelPower");
simsignal_t JanusMac::energyBusySignal = registerSignal("energyBusy");
simsignal_t JanusMac::accessBusySignal = registerSignal("accessBusy");
simsignal_t JanusMac::backgroundEstimateSignal = registerSignal("backgroundEstimate");
simsignal_t JanusMac::singleRepeatOutcomeSignal = registerSignal("singleRepeatOutcome");
simsignal_t JanusMac::experimentWakeSignal = registerSignal("experimentWake");
static const simsignal_t decoderPowerSignal = cComponent::registerSignal("decoderPower");

JanusMac::~JanusMac()
{
    unsubscribeAll();
    cancelAndDelete(repeatTimer);
    cancelAndDelete(falseWakeTimer);
    cancelAndDelete(decoderTimer);
    cancelAndDelete(wakeTimer);
    cancelAndDelete(observationTimer);
    delete pendingPacket;
}

void JanusMac::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        provider.reference(gate("packetIn"), true);
        auto module = getModuleFromPar<cModule>(par("radioModule"), this);
        radio = check_and_cast<IRadio *>(module);
        Hz bandwidth(module->par("bandwidth"));
        if (par("enableChatCargo") && (bandwidth != Hz(4160) || Hz(module->par("centerFrequency")) != Hz(11520)))
            throw cRuntimeError("JANUS chat cargo requires Band A");
        double backgroundPower = par("backgroundPower");
        if (!std::isfinite(backgroundPower) || backgroundPower <= 0)
            throw cRuntimeError("JANUS backgroundPower must be finite and positive");
        busyThreshold = backgroundPower * std::pow(10, 0.3);
        const char *mode = par("backgroundEstimationMode");
        if (strcmp(mode, "fixed") == 0)
            adaptiveBackground = false;
        else if (strcmp(mode, "adaptive") == 0)
            adaptiveBackground = true;
        else
            throw cRuntimeError("Unknown JANUS backgroundEstimationMode '%s'", mode);
        windowDuration = janusChipDuration(bandwidth, observationChips);
        baselineDuration = janusChipDuration(bandwidth, baselineChips);
        if (windowDuration <= SIMTIME_ZERO || 11 * windowDuration != baselineDuration)
            throw cRuntimeError("Simulation time resolution cannot represent the JANUS slot as 11 observation windows");
        if (module->hasPar("chipMultiplier"))
            baselineDuration *= checkedChipMultiplier(module->par("chipMultiplier"));
        if (par("reservationWakeTones"))
            wakeTimer = new cMessage("JANUS reservation prefix");
        observationTimer = new cMessage("JANUS channel observation");
        // Give same-time receive completion and its gate delivery priority.
        observationTimer->setSchedulingPriority(1);
        module->subscribe(transmissionEndedSignal, this);
        singleRepeatService = par("singleRepeatService");
        experimentWakeReceiver = par("experimentWakeReceiver");
        if (!experimentWakeReceiver && (*par("decoderBatteryModule").stringValue() || simtime_t(par("decoderStartup")) != SIMTIME_ZERO))
            throw cRuntimeError("Decoder startup and battery require experimentWakeReceiver");
        if (experimentWakeReceiver) {
            const char *detectorMode = par("wakeDetectorMode");
            if (strcmp(detectorMode, "marker") == 0)
                toneWakeDetector = false;
            else if (strcmp(detectorMode, "tones") == 0)
                toneWakeDetector = true;
            else
                throw cRuntimeError("Unknown JANUS wakeDetectorMode '%s'", detectorMode);
            double minTonePower = par("wakeToneMinPower");
            if (!std::isfinite(minTonePower) || minTonePower < 0)
                throw cRuntimeError("Invalid JANUS wake tone power threshold");
            double probability = par("wakeProbability");
            double detectorPower = par("detectorPower");
            double awakePower = par("awakePower");
            double startupPower = par("startupPower");
            simtime_t startup = par("decoderStartup");
            simtime_t falseWake = par("falseWakeTime");
            if (singleRepeatService || !std::isfinite(probability) || probability < 0 || probability > 1 ||
                !std::isfinite(startupPower) || startupPower < 0 || startup < SIMTIME_ZERO || startup > simtime_t(par("awakeDuration")) ||
                !std::isfinite(detectorPower) || !std::isfinite(awakePower) || detectorPower < 0 || awakePower < detectorPower ||
                simtime_t(par("awakeDuration")) <= SIMTIME_ZERO || (falseWake < SIMTIME_ZERO && falseWake != SimTime(-1)))
                throw cRuntimeError("Invalid receive-only JANUS wake experiment parameters");
            if (*par("decoderBatteryModule").stringValue())
                decoderBattery = getModuleFromPar<power::IEpEnergyStorage>(par("decoderBatteryModule"), this);
            decoderTimer = new cMessage("Decoder power transition");
            // A detection exactly at sleep time extends the existing window.
            decoderTimer->setSchedulingPriority(2);
            if (falseWake >= SIMTIME_ZERO) {
                falseWakeTimer = new cMessage("Spurious JANUS detection");
                scheduleAt(falseWake, falseWakeTimer);
            }
        }
        if (singleRepeatService) {
            repeatTimer = new cMessage("JANUS single-repeat deadline");
            // See ordinary radio events and the final priority-1 observation first.
            repeatTimer->setSchedulingPriority(2);
            module->subscribe(transmissionStartedSignal, this);
        }
        if (adaptiveBackground || singleRepeatService || toneWakeDetector)
            module->subscribe(IRadio::radioModeChangedSignal, this);
    }
    else if (stage == INITSTAGE_LAST && experimentWakeReceiver) {
        if (toneWakeDetector) {
            auto mediumModule = check_and_cast<cModule *>(const_cast<IRadioMedium *>(radio->getMedium()));
            mediumModule->subscribe(IRadioMedium::signalArrivalStartedSignal, this);
            mediumModule->subscribe(IRadioMedium::signalArrivalEndedSignal, this);
        }
        emit(decoderPowerSignal, par("detectorPower").doubleValue());
    }
}

void JanusMac::handleMessage(cMessage *message)
{
    if (message == observationTimer)
        completeObservation();
    else if (message == wakeTimer)
        sendWakePart();
    else if (message == repeatTimer)
        handleRepeatTimer();
    else if (message == falseWakeTimer)
        wakeDecoder(true);
    else if (message == decoderTimer)
        updateDecoderPower();
    else
        handleReceivedPacket(check_and_cast<Packet *>(message));
}

void JanusMac::finish()
{
    if (experimentWakeReceiver) {
        const auto awake = previousAwakeTime + (std::min(simTime(), awakeUntil) - awakeSince);
        auto startup = startupTime;
        if (simTime() < decoderReady)
            startup -= decoderReady - simTime();
        const auto energy = (awake - startup).dbl() * par("awakePower").doubleValue() +
                            startup.dbl() * par("startupPower").doubleValue() +
                            (simTime() - awake).dbl() * par("detectorPower").doubleValue();
        recordScalar("decoderStartupTime", startup.dbl(), "s");
        if (decoderBattery)
            recordScalar("decoderResidualEnergy", decoderBattery->getResidualEnergyCapacity().get(), "J");
        recordScalar("experimentReceiverEnergy", energy, "J");
        recordScalar("decoderAwakeTime", awake.dbl(), "s");
        recordScalar("detectedMarkers", detectedMarkers);
        recordScalar("missedMarkers", missedMarkers);
        recordScalar("falseWakes", falseWakes);
        recordScalar("sleepingDrops", sleepingDrops);
    }
    SimpleModule::finish();
}

void JanusMac::updateDecoderPower()
{
    decoderRunning = simTime() < awakeUntil;
    if (decoderRunning)
        rescheduleAt(simTime() < decoderReady ? decoderReady : awakeUntil, decoderTimer);
    emit(decoderPowerSignal, par(!decoderRunning ? "detectorPower" : simTime() < decoderReady ? "startupPower" : "awakePower").doubleValue());
}

void JanusMac::wakeDecoder(bool spurious)
{
    if (decoderBattery && decoderBattery->getResidualEnergyCapacity() <= J(0))
        return;
    const simtime_t duration = par("awakeDuration");
    if (duration > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("JANUS decoder wake interval exceeds simulation time range");
    // Touching intervals also permit a frame spanning the detection instant.
    if (simTime() > awakeUntil) {
        previousAwakeTime += awakeUntil - awakeSince;
        awakeSince = simTime();
    }
    awakeUntil = simTime() + duration;
    if (!decoderRunning) {
        simtime_t startup = par("decoderStartup");
        decoderReady = simTime() + startup;
        startupTime += startup;
    }
    updateDecoderPower();
    if (spurious)
        falseWakes++;
    else
        detectedMarkers++;
    emit(experimentWakeSignal, spurious ? 2L : 1L);
}

bool JanusMac::acceptWhileDutyCycling(const Packet& packet, const JanusHeader& header)
{
    // The marker is a separate baseline. A decoding error is handled by the
    // radio/MAC before this optional detector can classify a valid marker.
    if (!toneWakeDetector && experiment::isWakeMarker(header)) {
        const double probability = par("wakeProbability");
        if (probability == 1 || (probability > 0 && getRNG(0)->doubleRand() < probability))
            wakeDecoder(false);
        else {
            missedMarkers++;
            emit(experimentWakeSignal, 0L);
        }
        return false;
    }
    const auto timing = packet.getTag<SignalTimeInd>();
    // Require uninterrupted decoder availability over [start, end).
    if (timing->getStartTime() >= std::max(awakeSince, decoderReady) && timing->getEndTime() <= awakeUntil &&
        (!decoderBattery || decoderBattery->getResidualEnergyCapacity() > J(0)))
        return true;
    sleepingDrops++;
    return false;
}

void JanusMac::observeWakeTone(const IReception *reception, bool started)
{
    if (reception->getReceiverRadio() != radio)
        return;
    if (started) {
        // INET can report the next arrival before the previous end at the
        // same tick. Complete that half-open interval exactly once.
        if (activeWakeTone && activeWakeTone->getEndTime() == reception->getStartTime())
            observeWakeTone(activeWakeTone, false);
        const auto analog = dynamic_cast<const DimensionalReceptionAnalogModel *>(reception->getAnalogModel());
        const auto transmitter = reception->getTransmission()->getTransmitterRadio();
        const Hz bandwidth(getModuleFromPar<cModule>(par("radioModule"), this)->par("bandwidth"));
        const Hz center(getModuleFromPar<cModule>(par("radioModule"), this)->par("centerFrequency"));
        const auto duration = janusChipDuration(bandwidth, 4);
        if (observedWakeTones && (reception->getStartTime() != lastWakeToneEnd || transmitter != wakeToneSource))
            observedWakeTones = 0;
        const auto frequency = center + bandwidth * ((observedWakeTones - 1) / 2.0);
        if (radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER && analog &&
            reception->getDuration() == duration && analog->getCenterFrequency() == frequency &&
            analog->getBandwidth() == bandwidth / 26.0) {
            activeWakeTone = reception;
            wakeToneSource = transmitter;
        }
        else {
            activeWakeTone = nullptr;
            observedWakeTones = 0;
        }
    }
    else if (activeWakeTone == reception) {
        activeWakeTone = nullptr;
        const auto analog = check_and_cast<const DimensionalReceptionAnalogModel *>(reception->getAnalogModel());
        const double receivedPower = analog->computeMinPower(reception->getStartTime(), reception->getEndTime()).get();
        if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER || !std::isfinite(receivedPower) || receivedPower <= 0 ||
            receivedPower < par("wakeToneMinPower").doubleValue()) {
            observedWakeTones = 0;
            return;
        }
        lastWakeToneEnd = reception->getEndTime();
        if (++observedWakeTones == 3) {
            observedWakeTones = 0;
            const double probability = par("wakeProbability");
            if (probability == 1 || (probability > 0 && getRNG(0)->doubleRand() < probability))
                wakeDecoder(false);
            else {
                missedMarkers++;
                emit(experimentWakeSignal, 0L);
            }
        }
    }
}

queueing::IPassivePacketSource *JanusMac::getProvider(const cGate *gate)
{
    return gate == this->gate("packetIn") ? provider.getNullable() : nullptr;
}

void JanusMac::handleCanPullPacketChanged(const cGate *gate)
{
    Enter_Method("handleCanPullPacketChanged");
    if (gate == this->gate("packetIn"))
        acquirePacket();
}

void JanusMac::handlePullPacketProcessed(Packet *, const cGate *, bool)
{
    throw cRuntimeError("JANUS needs whole-packet pulling");
}

void JanusMac::acquirePacket()
{
    if (experimentWakeReceiver && provider.canPullSomePacket())
        throw cRuntimeError("The JANUS wake experiment requires a receive-only node");
    if (phase == REPEAT_OBSERVATION) {
        handleEligibleEmergency();
        return;
    }
    if (phase != IDLE)
        return;
    if (singleRepeatService && radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
        return;
    while (auto packet = provider.canPullPacket()) {
        if (singleRepeatService && handleEligibleEmergency())
            return;
        phase = ACQUIRING;
        auto request = packet->findTag<JanusScheduleReq>();
        if (!singleRepeatService || !request) {
            auto header = decodeJanusHeader(*packet);
            if (!header && par("enableV3RawCargo") && par("transmitLegacy"))
                header = validateV3RawCargo(*packet);
            if (!header && (par("enableChatCargo") || par("enableAnnexD")) && !packet->hasBitError()) {
                auto protocol = packet->findTag<PacketProtocolTag>();
                if (protocol && protocol->getProtocol() == &janusProtocol) {
                    if (par("enableAnnexD") && decodeAnnexD(*packet, baselineDuration, true))
                        header = packet->peekAtFront<JanusHeader>(b(64));
                    else if (par("enableChatCargo"))
                        header = validateJanusChat(*packet, baselineDuration, true);
                }
            }
            if (header && par("enableV3RawCargo") && header->getVersion() == 3 &&
                header->getClassUserId() == 16 && header->getApplicationType() == 0 &&
                (header->getApplicationData() & 63) != 0 && packet->getDataLength() == B(8))
                header = nullptr; // The declared cargo must accompany the baseline.
            if (header && (header->getVersion() == janusPacketVersion ||
                    (header->getVersion() == 3 && par("transmitLegacy") && computeJanusCrc(*header) == header->getCrc()))) {
                pendingPacket = provider.pullPacket();
                break;
            }
        }
        else {
            if (request->getFollowUp() && isMatchingFollowUp(*packet))
                break;
            auto header = validateScheduleRequest(*packet);
            auto schedule = header ? decodeJanusSchedule(*header) : std::nullopt;
            if (header && !request->getFollowUp() && !singleRepeat &&
                request->getAnnouncementId() > lastAnnouncementId && schedule && schedule->repeat &&
                schedule->interval >= baselineDuration + initialObservationChips / observationChips * windowDuration) {
                lastAnnouncementId = request->getAnnouncementId();
                singleRepeat = SingleRepeat{lastAnnouncementId, header->getApplicationData() & observationMask,
                    header->getClassUserId(), header->getApplicationType(), *schedule, SIMTIME_ZERO, std::nullopt};
                pendingPacket = provider.pullPacket();
                break;
            }
        }
        auto invalid = provider.pullPacket();
        take(invalid);
        discardPacket(invalid, OTHER_PACKET_DROP);
        phase = IDLE;
    }
    if (!pendingPacket) {
        phase = IDLE;
        return;
    }
    take(pendingPacket);
    startOrdinaryAccess();
}

void JanusMac::startOrdinaryAccess()
{
    phase = INITIAL_OBSERVATION;
    if (pendingPacket->findTag<JanusEmergencyReq>() != nullptr) {
        transmitPendingPacket();
        return;
    }
    removeExpiredOccupancy();
    observedWindows = 0;
    lastBusyEnd.reset();
    if (adaptiveBackground)
        backgroundEstimator.reset();
    if (!adaptiveBackground || radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER)
        scheduleAfter(windowDuration, observationTimer);
}

void JanusMac::completeObservation()
{
    ASSERT(phase == INITIAL_OBSERVATION || phase == WAITING_FOR_IDLE || phase == CONTENTION || phase == REPEAT_OBSERVATION);
    const bool repeatObservation = phase == REPEAT_OBSERVATION;
    simtime_t end = simTime();
    simtime_t start = end - windowDuration;
    W power = measureJanusChannelPower(*radio, start, end);
    bool initialReady = false;
    if (adaptiveBackground && (phase == INITIAL_OBSERVATION || repeatObservation)) {
        initialReady = backgroundEstimator.addInitialSample(power.get());
        observedWindows++;
        if (!initialReady) {
            emit(channelPowerSignal, power.get());
            scheduleAfter(windowDuration, observationTimer);
            return;
        }
        emit(backgroundEstimateSignal, backgroundEstimator.getEstimate());
    }
    bool energyBusy = adaptiveBackground ? backgroundEstimator.isBusy(power.get()) : power.get() > busyThreshold;
    bool accessBusy = energyBusy || overlapsOccupancy(start, end);
    emit(channelPowerSignal, power.get());
    emit(energyBusySignal, energyBusy);
    emit(accessBusySignal, accessBusy);
    if (repeatObservation && phase != REPEAT_OBSERVATION)
        return;
    if (adaptiveBackground && !initialReady) {
        backgroundEstimator.update(power.get(), energyBusy);
        emit(backgroundEstimateSignal, backgroundEstimator.getEstimate());
    }
    if (accessBusy)
        lastBusyEnd = end;
    removeExpiredOccupancy();

    if (repeatObservation) {
        finalRepeatWindowBusy = accessBusy;
        if (!adaptiveBackground && ++observedWindows < initialObservationChips / observationChips)
            scheduleAfter(windowDuration, observationTimer);
        return;
    }
    if (phase == INITIAL_OBSERVATION &&
        (adaptiveBackground ? initialReady : ++observedWindows == initialObservationChips / observationChips)) {
        if (accessBusy)
            phase = WAITING_FOR_IDLE;
        else if (canTransmit()) {
            transmitPendingPacket();
            return;
        }
        else
            enterContention();
    }
    else if (phase == WAITING_FOR_IDLE && !accessBusy)
        enterContention();
    else if (phase == CONTENTION) {
        const auto decision = contention.observe(accessBusy, baselineChips / observationChips);
        if (decision == JanusContention::GIVE_UP) {
            if (singleRepeat && !singleRepeat->departure)
                singleRepeat.reset();
            discardPacket(pendingPacket, CONGESTION);
            pendingPacket = nullptr;
            phase = IDLE;
            acquirePacket();
            return;
        }
        if (decision == JanusContention::DRAW && canTransmit() && getRNG(0)->doubleRand() < contention.probability()) {
            transmitPendingPacket();
            return;
        }
    }
    scheduleAfter(windowDuration, observationTimer);
}

Ptr<const JanusHeader> JanusMac::validateScheduleRequest(const Packet& packet) const
{
    if (packet.hasBitError() || packet.findTag<JanusEmergencyReq>() != nullptr)
        return nullptr;
    auto protocol = packet.findTag<PacketProtocolTag>();
    if (protocol == nullptr || protocol->getProtocol() != &janusProtocol)
        return nullptr;
    auto header = decodeJanusHeader(packet);
    return header != nullptr && header->getVersion() == janusPacketVersion && computeJanusCrc(*header) == header->getCrc() ? header : nullptr;
}

bool JanusMac::isMatchingFollowUp(const Packet& packet) const
{
    if (!singleRepeat || !singleRepeat->departure)
        return false;
    auto request = packet.findTag<JanusScheduleReq>();
    if (request == nullptr || !request->getFollowUp() || request->getAnnouncementId() != singleRepeat->id)
        return false;
    auto header = validateScheduleRequest(packet);
    auto schedule = header ? decodeJanusSchedule(*header) : std::nullopt;
    bool validSchedule = header && (!header->getScheduleFlag() ||
        (schedule && schedule->repeat && schedule->index == singleRepeat->schedule.index));
    return validSchedule && (header->getApplicationData() & observationMask) == singleRepeat->observation &&
           (header->getScheduleFlag() || header->getApplicationData() == singleRepeat->observation) &&
           header->getClassUserId() == singleRepeat->classUserId && header->getApplicationType() == singleRepeat->applicationType;
}

void JanusMac::finishRepeat(SingleRepeatOutcome outcome)
{
    ASSERT(singleRepeat && singleRepeat->departure);
    if (phase == REPEAT_OBSERVATION)
        cancelEvent(observationTimer);
    cancelEvent(repeatTimer);
    singleRepeat.reset();
    emit(singleRepeatOutcomeSignal, static_cast<intval_t>(outcome));
}

bool JanusMac::handleEligibleEmergency()
{
    if (!singleRepeat || !singleRepeat->departure)
        return false;
    auto packet = provider.canPullPacket();
    if (packet == nullptr || packet->findTag<JanusEmergencyReq>() == nullptr ||
        packet->findTag<JanusScheduleReq>() != nullptr)
        return false;
    auto header = decodeJanusHeader(*packet);
    if (!header || header->getVersion() != janusPacketVersion)
        return false;
    if (phase == REPEAT_OBSERVATION)
        cancelEvent(observationTimer);
    phase = ACQUIRING;
    pendingPacket = provider.pullPacket();
    take(pendingPacket);
    finishRepeat(REPEAT_EMERGENCY);
    transmitPendingPacket();
    return true;
}

void JanusMac::handleRepeatTimer()
{
    ASSERT(singleRepeat && singleRepeat->departure);
    const auto departure = *singleRepeat->departure;
    if (simTime() < departure) {
        if (phase != IDLE || radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
            finishRepeat(REPEAT_UNAVAILABLE);
        else if (!handleEligibleEmergency()) {
            phase = REPEAT_OBSERVATION;
            observedWindows = 0;
            finalRepeatWindowBusy = false;
            lastBusyEnd.reset();
            if (adaptiveBackground)
                backgroundEstimator.reset();
            scheduleAfter(windowDuration, observationTimer);
            scheduleAt(departure, repeatTimer);
        }
        return;
    }
    ASSERT(simTime() == departure && phase == REPEAT_OBSERVATION);
    if (handleEligibleEmergency())
        return;
    SingleRepeatOutcome outcome;
    if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER || observedWindows != initialObservationChips / observationChips)
        outcome = REPEAT_UNAVAILABLE;
    else if (finalRepeatWindowBusy || !canTransmit())
        outcome = REPEAT_BUSY;
    else {
        auto packet = provider.canPullPacket();
        if (packet != nullptr && isMatchingFollowUp(*packet)) {
            const bool announcesNext = decodeJanusHeader(*packet)->getScheduleFlag();
            if (announcesNext && (baselineDuration > SimTime::getMaxTime() - simTime() ||
                !singleRepeat->schedule.occupancy(simTime(), simTime() + baselineDuration, baselineDuration))) {
                finishRepeat(REPEAT_UNAVAILABLE);
                phase = IDLE;
                acquirePacket();
                return;
            }
            phase = ACQUIRING;
            pendingPacket = provider.pullPacket();
            take(pendingPacket);
            if (announcesNext) {
                cancelEvent(repeatTimer);
                singleRepeat->departure.reset();
                emit(singleRepeatOutcomeSignal, static_cast<intval_t>(REPEAT_SENT));
            }
            else
                finishRepeat(REPEAT_SENT);
            transmitPendingPacket();
            return;
        }
        outcome = REPEAT_MISSING;
    }
    finishRepeat(outcome);
    phase = IDLE;
    acquirePacket();
}

void JanusMac::enterContention()
{
    phase = CONTENTION;
    contention = {};
}

bool JanusMac::needsWakeTones() const
{
    if (!wakeTimer || !pendingPacket)
        return false;
    if (pendingPacket->getDataLength() > b(64))
        return !validateV3RawCargo(*pendingPacket); // Raw class 016-00 has no reservation.
    auto header = decodeJanusHeader(*pendingPacket);
    auto schedule = header ? decodeReceivedJanusSchedule(*header, par("transmitLegacy")) : std::nullopt;
    return schedule && !schedule->repeat;
}

bool JanusMac::canTransmit() const
{
    auto duration = needsWakeTones() ? baselineDuration + 3 * (windowDuration / 4) + SimTime(400, SIMTIME_MS) : baselineDuration;
    if (pendingPacket && pendingPacket->getDataLength() > b(64))
        duration += baselineDuration / 11 * (pendingPacket->getDataLength().get<B>() - 8 + 1);
    if (duration > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("JANUS transmission end exceeds the simulation time range");
    return (!lastBusyEnd || simTime() - *lastBusyEnd >= windowDuration * 11) &&
           !overlapsOccupancy(simTime(), simTime() + duration);
}

void JanusMac::transmitPendingPacket()
{
    if (singleRepeatService) {
        if (singleRepeat && !singleRepeat->departure) {
            if (baselineDuration > SimTime::getMaxTime() - simTime() ||
                !singleRepeat->schedule.occupancy(simTime(), simTime() + baselineDuration, baselineDuration)) {
                singleRepeat.reset();
                auto packet = pendingPacket;
                pendingPacket = nullptr;
                discardPacket(packet, OTHER_PACKET_DROP);
                phase = IDLE;
                acquirePacket();
                return;
            }
            singleRepeat->dispatchTime = simTime();
        }
        pendingPacket->removeTagIfPresent<JanusScheduleReq>();
    }
    phase = TRANSMITTING;
    radio->setRadioMode(IRadio::RADIO_MODE_TRANSMITTER);
    if (radio->getRadioMode() != IRadio::RADIO_MODE_TRANSMITTER)
        throw cRuntimeError("JANUS requires zero radio switching delays");
    nextTone = needsWakeTones() ? 0 : 3;
    sendWakePart();
}

void JanusMac::sendWakePart()
{
    if (nextTone < 3) {
        // The placeholder carries no baseline data. The PHY emits energy
        // in one frequency bin and the MAC holds the queued reservation.
        auto tone = new Packet("JANUS wake tone", makeShared<ByteCountChunk>(B(1)));
        tone->addTag<PacketProtocolTag>()->setProtocol(&janusProtocol);
        tone->addTag<JanusWakeToneReq>()->setIndex(nextTone++);
        sendToRadio(tone);
        return;
    }
    auto packet = pendingPacket;
    pendingPacket = nullptr;
    if (packet->getDataLength() > b(64) && !validateV3RawCargo(*packet)) {
        const auto tones = encodeJanusTones(packet->peekDataAsBytes()->getBytes());
        packet->eraseAll();
        packet->insertAtBack(makeShared<BytesChunk>(tones));
        packet->getTagForUpdate<PacketProtocolTag>()->setProtocol(&janusToneProtocol);
    }
    sendToRadio(packet);
}

void JanusMac::sendToRadio(Packet *packet)
{
    // Ordinary access still defers. An emergency may start inside several
    // reservations. Honor the strongest applicable request without adding dB.
    int reductionDb = 0;
    for (const auto& slot : occupiedIntervals)
        if (slot.begin <= simTime() && simTime() < slot.end)
            reductionDb = std::max(reductionDb, slot.reductionDb);
    if (reductionDb)
        packet->addTag<JanusReductionReq>()->setReductionDb(reductionDb);
    send(packet, "radioOut");
}

void JanusMac::receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *)
{
    Enter_Method("receiveSignal");
    if (toneWakeDetector && (signal == IRadioMedium::signalArrivalStartedSignal || signal == IRadioMedium::signalArrivalEndedSignal))
        observeWakeTone(check_and_cast<const IReception *>(value), signal == IRadioMedium::signalArrivalStartedSignal);
    else if (signal == transmissionStartedSignal && phase == TRANSMITTING && singleRepeat && !singleRepeat->departure) {
        auto transmission = check_and_cast<const ITransmission *>(value);
        if (transmission->getStartTime() != singleRepeat->dispatchTime || transmission->getDuration() != baselineDuration)
            throw cRuntimeError("JANUS single-repeat service requires a zero-delay baseline transmission");
        singleRepeat->departure = transmission->getStartTime() + singleRepeat->schedule.interval;
        scheduleAt(*singleRepeat->departure - initialObservationChips / observationChips * windowDuration, repeatTimer);
    }
    else if (signal == transmissionEndedSignal && phase == TRANSMITTING) {
        if (pendingPacket) {
            // Defer to a new event so the radio can finish the previous tone.
            scheduleAfter(nextTone == 3 ? SimTime(400, SIMTIME_MS) : SIMTIME_ZERO, wakeTimer);
            return;
        }
        radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
        if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
            throw cRuntimeError("JANUS requires zero radio switching delays");
        phase = IDLE;
        acquirePacket();
    }
}

void JanusMac::receiveSignal(cComponent *, simsignal_t signal, intval_t value, cObject *)
{
    Enter_Method("receiveSignal");
    if (signal != IRadio::radioModeChangedSignal)
        return;
    if (toneWakeDetector && value != IRadio::RADIO_MODE_RECEIVER) {
        activeWakeTone = nullptr;
        observedWakeTones = 0;
    }
    if (phase == REPEAT_OBSERVATION && value != IRadio::RADIO_MODE_RECEIVER) {
        finishRepeat(REPEAT_UNAVAILABLE);
        phase = IDLE;
    }
    else if (singleRepeatService && phase == IDLE && value == IRadio::RADIO_MODE_RECEIVER)
        acquirePacket();
    if (!adaptiveBackground || phase == IDLE || phase == TRANSMITTING || phase == ACQUIRING)
        return;
    cancelEvent(observationTimer);
    phase = INITIAL_OBSERVATION;
    observedWindows = 0;
    backgroundEstimator.reset();
    if (value == IRadio::RADIO_MODE_RECEIVER)
        scheduleAfter(windowDuration, observationTimer);
}

void JanusMac::handleReceivedPacket(Packet *packet)
{
    if (par("transmitOnly")) {
        delete packet;
        return;
    }
    if (packet->hasBitError()) {
        discardPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    auto protocol = packet->findTag<PacketProtocolTag>();
    Ptr<const JanusHeader> header;
    bool deliver = true;
    if (protocol && protocol->getProtocol() == &janusToneProtocol) {
        // A decoded baseline can reserve time even if its independent cargo
        // codeword or CRC failed, or this station does not implement chat.
        const auto tones = packet->peekDataAsBytes()->getBytes();
        if (tones.size() > baselineChips) {
            const auto prefix = recoverJanusFrame({tones.begin(), tones.begin() + baselineChips});
            if (!prefix.empty()) {
                Packet baseline("JANUS baseline", makeShared<BytesChunk>(prefix));
                header = decodeJanusHeader(baseline);
                const auto frame = recoverJanusFrame(tones);
                deliver = (par("enableChatCargo") || par("enableAnnexD")) && !frame.empty();
                if (deliver) {
                    packet->eraseAll();
                    packet->insertAtBack(makeShared<BytesChunk>(frame));
                    packet->getTagForUpdate<PacketProtocolTag>()->setProtocol(&janusProtocol);
                    deliver = (par("enableAnnexD") && decodeAnnexD(*packet, baselineDuration, par("acceptLegacy")).has_value()) ||
                            (par("enableChatCargo") && validateJanusChat(*packet, baselineDuration, par("acceptLegacy")) != nullptr);
                }
            }
        }
    }
    else if (protocol && protocol->getProtocol() == &janusProtocol) {
        header = decodeJanusHeader(*packet);
        if (!header && par("enableV3RawCargo") && par("acceptLegacy"))
            header = validateV3RawCargo(*packet);
        // A decoded baseline cannot stand in for cargo that failed decoding.
        if (header && par("enableV3RawCargo") && header->getVersion() == 3 &&
            header->getClassUserId() == 16 && header->getApplicationType() == 0 &&
            (header->getApplicationData() & 63) != 0 && packet->getDataLength() == B(8))
            header = nullptr;
    }
    else {
        discardPacket(packet, NO_PROTOCOL_FOUND);
        return;
    }
    const bool legacy = header && header->getVersion() == 3 && par("acceptLegacy");
    if (!header || (!legacy && header->getVersion() != janusPacketVersion) || computeJanusCrc(*header) != header->getCrc()) {
        discardPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    if (experimentWakeReceiver && !acceptWhileDutyCycling(*packet, *header)) {
        delete packet;
        return;
    }
    recordOccupancy(*packet, *header);
    if (deliver)
        send(packet, "packetOut");
    else
        discardPacket(packet, (par("enableChatCargo") || par("enableAnnexD")) ? INCORRECTLY_RECEIVED : NO_PROTOCOL_FOUND);
}

void JanusMac::discardPacket(Packet *packet, PacketDropReason reason)
{
    PacketDropDetails details;
    details.setReason(reason);
    emit(packetDroppedSignal, packet, &details);
    delete packet;
}

bool JanusMac::overlapsOccupancy(simtime_t begin, simtime_t end) const
{
    return std::any_of(occupiedIntervals.begin(), occupiedIntervals.end(), [=](const auto& interval) {
        return interval.overlaps(begin, end);
    });
}

void JanusMac::removeExpiredOccupancy()
{
    auto expired = std::remove_if(occupiedIntervals.begin(), occupiedIntervals.end(), [](const auto& interval) {
        return interval.end <= simTime();
    });
    occupiedIntervals.erase(expired, occupiedIntervals.end());
}

void JanusMac::recordOccupancy(const Packet& packet, const JanusHeader& header)
{
    auto schedule = decodeReceivedJanusSchedule(header, par("acceptLegacy"));
    if (!schedule || (schedule->repeat && schedule->interval < baselineDuration))
        return;
    auto timing = packet.findTag<SignalTimeInd>();
    if (timing == nullptr)
        throw cRuntimeError("A JANUS schedule requires receive timestamps");
    if (phase == IDLE || phase == TRANSMITTING)
        removeExpiredOccupancy();
    // Annex B reserves time following the baseline, including the cargo.
    const auto baselineEnd = packet.getDataLength() > b(64) ? timing->getStartTime() + baselineDuration : timing->getEndTime();
    if (auto slot = schedule->occupancy(timing->getStartTime(), baselineEnd, baselineDuration)) {
        if (par("honorEmissionControl") && header.getClassUserId() == 13 && header.getApplicationType() == 0 &&
                header.getVersion() == janusPacketVersion && !schedule->repeat && packet.getDataLength() == b(64)) {
            if (auto request = decodeAnnexD(packet, baselineDuration)) {
                const auto& fields = request->fields;
                // Table XLIII uses 500 Hz steps. The model has one source
                // level for the whole burst, so any positive overlap counts.
                auto module = getModuleFromPar<cModule>(par("radioModule"), this);
                const double center = module->par("centerFrequency").doubleValueInUnit("Hz");
                const double halfWidth = module->par("bandwidth").doubleValueInUnit("Hz") / 2;
                const double lower = fields.at("lower") * 500;
                const double width = fields.at("bandwidth") * 500;
                if (fields.at("complete") || (width > 0 && lower < center + halfWidth && lower + width > center - halfWidth))
                    slot->reductionDb = fields.at("reduction");
            }
        }
        occupiedIntervals.push_back(*slot);
    }
}

} // namespace inet::janus
