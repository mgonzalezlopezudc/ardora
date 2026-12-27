// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritime/OceanMeasurement.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/maritime/MarineObservationSource.h"
#include "ardora/applications/maritime/MarineNumericReading.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
#include "ardora/applications/maritime/OceanControl.h"

namespace inet {

class OceanSensor : public MarineObservationSource
{
  protected:
    simtime_t lastSample, deadline, interval, slow, nextRegular, pendingInterval;
    // A propagation delay or restart may fall between wire timestamp ticks.
    // Acquire on the next representable instant, never before the requested time.
    static simtime_t acquisitionTime(simtime_t requested)
    {
        if (SimTime::getScaleExp() >= SIMTIME_NS)
            return requested;
        auto tick = requested.trunc(SIMTIME_NS);
        return tick == requested ? tick : tick + SimTime(1, SIMTIME_NS);
    }

    double arrival = INFINITY;
    double responseValue = 0;
    double previousReading = 0;
    simtime_t commandTime;
    uint32_t pendingId = 0;
    uint32_t lastAlert = 0;
    ocean::Control lastRequest, cachedReply;
    int changes = 0;
    int duplicates = 0;
    int invalid = 0;
    int alerts = 0;
    int controlsSent = 0;
    L3Address manager, neighbour, listener;
    int managerPort = 0;

    virtual void initialize(int stage) override
    {
        liveSensor = true;
        MarineObservationSource::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            deadline = par("lastSampleTime");
            interval = sendInterval;
            slow = par("slowInterval");
            nextRegular = startTime;
            responseValue = par("initialValue");
            managerPort = par("managerPort");
            readingUnit = MarineNumericReading::unitCode(par("quantity").stdstringValue());
            for (auto name : {"initialValue", "background", "insideFront", "frontStartX", "frontSpeed", "pulseDuration",
                              "responseTime", "bias", "noiseStdDev", "resolution", "sampleEnergy", "fastTrigger", "slowTrigger"}) {
                if (!std::isfinite(par(name).doubleValue()))
                    throw cRuntimeError("Nonfinite sensor parameter %s", name);
            }
            if (!MarineObservationCodec::encodeTimestamp(startTime) || !MarineObservationCodec::encodeTimestamp(interval) ||
                !MarineObservationCodec::encodeTimestamp(slow) ||
                !MarineObservationCodec::encodeTimestamp(SimTime(par("alertDelay").doubleValue())) ||
                deadline < startTime || par("frontSpeed").doubleValue() < 0 || par("pulseDuration").doubleValue() < 0 ||
                par("responseTime").doubleValue() < 0 || par("noiseStdDev").doubleValue() < 0 ||
                par("resolution").doubleValue() < 0 || par("sampleEnergy").doubleValue() < 0 ||
                (slow != SIMTIME_ZERO && (slow <= sendInterval || *par("managerAddress").stringValue())) ||
                par("fastTrigger").doubleValue() <= par("slowTrigger").doubleValue() || par("slowTrigger").doubleValue() < 0 ||
                managerPort <= 0 || managerPort > 65535 || SimTime(par("alertDelay").doubleValue()) <= SIMTIME_ZERO ||
                (maxBatchItems && (readingUnit != MarineNumericReading::CELSIUS || maxBatchWait > SimTime::getMaxTime() - deadline)) ||
                !MarineObservationCodec::encodeTimestamp(deadline))
                throw cRuntimeError("Invalid live sensor configuration");
            if (*par("managerAddress").stringValue()) {
                // Acquisition takes precedence over a command arriving at the same instant.
                sendTimer->setSchedulingPriority(-1);
                if (maxBatchItems)
                    throw cRuntimeError("Managed sensors require individual records");
            }
            if (*par("managerAddress").stringValue() && (interval.inUnit(SIMTIME_MS) <= 0 ||
                interval.inUnit(SIMTIME_MS) > UINT32_MAX || SimTime(interval.inUnit(SIMTIME_MS), SIMTIME_MS) != interval))
                throw cRuntimeError("Managed interval must fit whole milliseconds");
        }
    }

    virtual void handleStartOperation(LifecycleOperation *operation) override
    {
        auto mobility = check_and_cast<IMobility *>(getContainingNode(this)->getSubmodule("mobility"));
        double speed = par("frontSpeed");
        if (speed > 0)
            arrival = (mobility->getCurrentPosition().x - par("frontStartX").doubleValue()) / speed;
        manager = L3AddressResolver().resolve(par("managerAddress"));
        neighbour = L3AddressResolver().resolve(par("alertSource"));
        listener = L3AddressResolver().resolve(par("alertDestination"));
        // Lifecycle restart resumes at the next available tick. The sensor retains its state.
        if (nextRegular < simTime())
            nextRegular = simTime() <= deadline ? acquisitionTime(simTime()) : simTime();
        MarineObservationSource::handleStartOperation(operation);
    }

    virtual void scheduleNextSample() override
    {
        if (nextRegular <= deadline)
            scheduleAt(nextRegular, sendTimer);
    }

    void transmit(ocean::Control control, const L3Address& peer, int port)
    {
        socket.sendTo(control.packet(), peer, port);
        controlsSent++;
    }

    virtual void processSample() override
    {
        const auto now = simTime();
        if (!MarineObservationCodec::encodeTimestamp(now))
            throw cRuntimeError("Sensor time must be representable in whole nanoseconds");
        responseValue = ocean::response(responseValue, lastSample.dbl(), now.dbl(), par("background"), par("insideFront"),
                                        arrival, par("pulseDuration"), par("responseTime"));
        lastSample = now;
        double reading = responseValue + par("bias").doubleValue();
        double sigma = par("noiseStdDev");
        if (sigma > 0)
            reading += normal(0, sigma);
        double resolution = par("resolution");
        if (resolution > 0)
            reading = resolution * std::round(reading / resolution);
        if (!std::isfinite(reading))
            throw cRuntimeError("Nonfinite live measurement");
        emit(registerSignal("measurement"), reading);
        double delta = sampled ? reading - previousReading : 0;
        previousReading = reading;
        reportSample({now, reading});
        if (!listener.isUnspecified() && delta >= par("fastTrigger").doubleValue() && sampled <= UINT32_MAX)
            transmit({ocean::ALERT, static_cast<uint32_t>(sampled), 0}, listener, par("localPort").intValue());

        // An alert inserts a sample without moving the pending regular boundary.
        if (now == nextRegular) {
            enum Reason { FIXED, CHANGED, STEADY, HYSTERESIS, MANAGED };
            Reason reason = FIXED;
            if (pendingInterval > SIMTIME_ZERO && commandTime < now) {
                interval = pendingInterval;
                pendingInterval = SIMTIME_ZERO;
                changes++;
                reason = MANAGED;
                if (par("notifyChanges").boolValue())
                    transmit({ocean::NOTIFY, pendingId, static_cast<uint32_t>(interval.inUnit(SIMTIME_MS))}, manager, managerPort);
            }
            if (slow > SIMTIME_ZERO) {
                if (std::abs(delta) >= par("fastTrigger").doubleValue()) {
                    interval = sendInterval;
                    reason = CHANGED;
                }
                else if (std::abs(delta) <= par("slowTrigger").doubleValue()) {
                    interval = slow;
                    reason = STEADY;
                }
                else
                    reason = HYSTERESIS;
            }
            emit(registerSignal("intervalReason"), static_cast<intval_t>(reason));
            emit(registerSignal("nextInterval"), interval);
            if (interval > SimTime::getMaxTime() - now)
                return;
            nextRegular = now + interval;
        }
        scheduleNextSample();
    }

    virtual void socketDataArrived(UdpSocket *, Packet *packet) override
    {
        std::unique_ptr<Packet> owned(packet);
        auto address = packet->findTag<L3AddressInd>();
        auto port = packet->findTag<L4PortInd>();
        auto request = ocean::Control::read(packet);
        if (!address || !port || !request.id || !socket.isOpen()) {
            invalid++;
            return;
        }
        if (request.op == ocean::ALERT) {
            simtime_t delay = par("alertDelay");
            if (!neighbour.isUnspecified() && address->getSrcAddress() == neighbour &&
                port->getSrcPort() == par("localPort").intValue() && request.id > lastAlert && request.value == 0) {
                lastAlert = request.id;
                if (simTime() < nextRegular && delay < nextRegular - simTime() && delay <= deadline - simTime() &&
                    (!sendTimer->isScheduled() || sendTimer->getArrivalTime() == nextRegular)) {
                    auto extra = acquisitionTime(simTime() + delay);
                    if (extra >= nextRegular)
                        return;
                    rescheduleAt(extra, sendTimer);
                    emit(registerSignal("extraSampleAt"), extra);
                    alerts++;
                }
            }
            return;
        }
        if (manager.isUnspecified() || address->getSrcAddress() != manager || port->getSrcPort() != managerPort) {
            invalid++;
            return;
        }
        ocean::Control reply{ocean::REFUSED, request.id, 0};
        if (request.id == lastRequest.id && request.op == lastRequest.op && request.value == lastRequest.value) {
            reply = cachedReply;
            duplicates++;
        }
        else if (request.id > lastRequest.id) {
            if (request.op == ocean::READ && !request.value)
                reply = {ocean::STATUS, request.id, static_cast<uint32_t>(interval.inUnit(SIMTIME_MS))};
            else if (request.op == ocean::WRITE && request.value > 0 && request.value <= 3600000 &&
                     nextRegular <= deadline && pendingInterval == SIMTIME_ZERO) {
                pendingInterval = SimTime(request.value, SIMTIME_MS);
                commandTime = simTime();
                pendingId = request.id;
                reply = {ocean::ACCEPTED, request.id, request.value};
            }
            lastRequest = request;
            cachedReply = reply;
        }
        if (reply.op == ocean::REFUSED)
            invalid++;
        transmit(reply, manager, managerPort);
    }

    virtual void refreshDisplay() const override
    {
        if (par("showReadings").boolValue() && sampled) {
            char label[96];
            snprintf(label, sizeof(label), "%.2f %s  |  %llu sent", previousReading,
                    par("quantity").stringValue(), static_cast<unsigned long long>(nextSequence));
            getContainingNode(this)->getDisplayString().setTagArg("t", 0, label);
        }
    }

    virtual void finish() override
    {
        MarineObservationSource::finish();
        recordScalar("acquisitionEnergyJ", sampled * par("sampleEnergy").doubleValue());
        recordScalar("intervalChanges", changes);
        recordScalar("repeatedCommands", duplicates);
        recordScalar("invalidCommands", invalid);
        recordScalar("alertSamplesScheduled", alerts);
        recordScalar("controlBytesSent", controlsSent * ocean::Control::SIZE);
    }
};

Define_Module(OceanSensor);

} // namespace inet
