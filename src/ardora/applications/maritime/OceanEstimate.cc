// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/applications/maritime/MarineNumericReading.h"
#include "ardora/applications/maritime/MarineObservationCodec.h"
#include "ardora/applications/maritime/OceanMeasurement.h"
#include "inet/common/Simsignals.h"

namespace inet {

// Maintain one value per station at the gateway. The grid evaluator
// assigns points to stations independently of which readings arrived.
class OceanEstimate : public cSimpleModule, public cListener
{
  protected:
    ocean::Latest latest;
    cMessage *tick = nullptr;
    simtime_t period, maxAge;
    uint32_t sourceId = 0;

    virtual void initialize() override
    {
        period = par("period");
        maxAge = par("maxAge");
        auto id = par("sourceId").intValue();
        if (period <= SIMTIME_ZERO || maxAge <= SIMTIME_ZERO || id <= 0 || id > UINT32_MAX)
            throw cRuntimeError("Invalid ocean estimate settings");
        sourceId = id;
        auto gateway = getModuleByPath(par("gateway").stringValue());
        if (!gateway || par("firstEvaluation").doubleValue() < 0)
            throw cRuntimeError("Invalid gateway or first evaluation time");
        gateway->subscribe(packetReceivedSignal, this);
        tick = new cMessage("evaluate buoy observation");
        tick->setSchedulingPriority(10); // Include same-time packet arrivals.
        scheduleAt(par("firstEvaluation"), tick);
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        auto packet = check_and_cast<Packet *>(value);
        simtime_t created;
        auto header = MarineObservationCodec::readHeader(*packet, MarineNumericReading::BYTES, simTime(), created);
        if (!header || header->getSourceId() != sourceId)
            return;
        auto data = MarineObservationCodec::readBytes(*packet);
        if (!data)
            return;
        const auto& bytes = data->getBytes();
        auto offset = MarineObservationCodec::HEADER_BYTES;
        if (!MarineNumericReading::isValid(bytes.data() + offset, bytes.size() - offset))
            return;
        uint64_t bits = 0;
        for (size_t i = offset + 10; i < bytes.size(); ++i)
            bits = bits << 8 | bytes[i];
        double reading;
        std::memcpy(&reading, &bits, sizeof(reading));
        latest.accept(created.raw(), reading);
    }

    virtual void refreshDisplay() const override
    {
        char label[64] = "No fresh reading";
        if (latest.covered(simTime().raw(), maxAge.raw()))
            snprintf(label, sizeof(label), "%.2f degC", latest.value);
        getDisplayString().setTagArg("t", 0, label);
    }

    virtual void handleMessage(cMessage *) override
    {
        if (latest.covered(simTime().raw(), maxAge.raw()))
            emit(registerSignal("estimate"), latest.value);
        scheduleAfter(period, tick);
    }

  public:
    virtual ~OceanEstimate() { unsubscribeAll(); cancelAndDelete(tick); }
};

Define_Module(OceanEstimate);

} // namespace inet
