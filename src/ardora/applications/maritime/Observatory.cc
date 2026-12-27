// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritime/MarineNumericReading.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/maritime/MarineObservationGateway.h"
#include "ardora/applications/maritime/MarineObservationSink.h"
#include "inet/common/ModuleAccess.h"
#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet {

class SurveyReturnGateway : public MarineObservationGateway, public cListener
{
    bool returned = false;
    bool synchronized = false;

    void initialize(int stage) override
    {
        MarineObservationGateway::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            getModuleByPath(par("missionModule").stringValue())->subscribe("dockState", this);
            getModuleByPath(par("syncModule").stringValue())->subscribe("clockFitReady", this);
        }
    }

    void receiveSignal(cComponent *, simsignal_t, intval_t state, cObject *) override
    {
        Enter_Method_Silent();
        returned = state == par("returnState").intValue();
        rescheduleService();
    }

    void receiveSignal(cComponent *, simsignal_t, bool ready, cObject *) override
    {
        Enter_Method_Silent();
        synchronized = ready;
        rescheduleService();
    }

    std::optional<simtime_t> getNextServiceTime() const override
    {
        // The base queue still expires overdue records while contact is closed.
        return returned && synchronized ? MarineObservationGateway::getNextServiceTime() : std::nullopt;
    }

    void refreshDisplay() const override
    {
        char label[96];
        snprintf(label, sizeof(label), "%s  |  %zu stored", !synchronized ? "No clock fit" :
                returned ? "Returned" : "Collecting", getQueuedRecords().size());
        getContainingNode(this)->getDisplayString().setTagArg("t", 0, label);
    }

    using cListener::finish;
    void finish() override
    {
        recordScalar("clockReady", synchronized);
        recordScalar("returned", returned);
        MarineObservationGateway::finish();
    }

  public:
    ~SurveyReturnGateway() override { unsubscribeAll(); }
};

Define_Module(SurveyReturnGateway);

class CoastalWatch : public MarineObservationSink
{
    bool warned = false;
    simtime_t ageLimit;
    L3Address warningDestination;
    int warningPort = 0;

    void initialize(int stage) override
    {
        MarineObservationSink::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            ageLimit = par("warningAge");
            warningPort = par("warningPort");
            if (ageLimit <= SIMTIME_ZERO || !std::isfinite(par("alarmThreshold").doubleValue()) ||
                warningPort < 1 || warningPort > 65535)
                throw cRuntimeError("Invalid coastal warning parameters");
        }
    }

    void handleStartOperation(LifecycleOperation *operation) override
    {
        MarineObservationSink::handleStartOperation(operation);
        warningDestination = L3AddressResolver().resolve(par("warningAddress"));
        if (warningDestination.isUnspecified())
            throw cRuntimeError("Missing coastal warning destination");
    }

    void socketDataArrived(UdpSocket *input, Packet *packet) override
    {
        // The sink owns and deletes the packet. Retain its immutable wire image
        // only until the sink has decided whether this was a new observation.
        auto before = unique;
        simtime_t created;
        auto header = MarineObservationCodec::readHeader(*packet, MarineNumericReading::BYTES, simTime(), created);
        auto bytes = header ? MarineObservationCodec::readBytes(*packet) : nullptr;
        MarineObservationSink::socketDataArrived(input, packet);
        if (!bytes || warned || unique == before || simTime() - created >= ageLimit)
            return;
        auto value = MarineNumericReading::decodeValue(bytes->getBytes().data() + MarineObservationCodec::HEADER_BYTES,
                                                       header->getPayloadLength());
        if (value && *value >= par("alarmThreshold").doubleValue()) {
            socket.sendTo(new Packet("frontWarning", bytes), warningDestination, warningPort);
            warned = true;
            emit(registerSignal("warningSource"), static_cast<intval_t>(header->getSourceId()));
        }
    }

    void refreshDisplay() const override
    {
        char label[96];
        snprintf(label, sizeof(label), "%lld received  |  %s", static_cast<long long>(unique), warned ? "WARNING" : "Monitoring");
        getContainingNode(this)->getDisplayString().setTagArg("t", 0, label);
    }
};

Define_Module(CoastalWatch);

} // namespace inet
