// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/SimpleModule.h"
#include "inet/common/packet/Packet.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/power/contract/IEpEnergyConsumer.h"
#include "inet/power/contract/IEpEnergyGenerator.h"
#include "inet/power/contract/IEpEnergyStorage.h"

namespace inet {

class AddressWakeController : public SimpleModule
{
    using Radio = physicallayer::IRadio;
    Radio *radio = nullptr;
    cMessage *sleep = nullptr;
    simtime_t duration;
    int address = 0, wrong = 0, invalid = 0;

    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            radio = check_and_cast<Radio *>(getModuleByPath(par("radioModule").stringValue()));
            duration = par("awakeDuration");
            if (par("address").intValue() < 0 || par("address").intValue() > 255 || duration <= SIMTIME_ZERO)
                throw cRuntimeError("Expected one-byte wake address and positive awakeDuration");
            address = par("address");
            sleep = new cMessage("end of receive window");
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER && radio->getRadioMode() != Radio::RADIO_MODE_SLEEP)
            throw cRuntimeError("Wake controller requires a sleeping main receiver");
    }

    void handleMessage(cMessage *msg) override
    {
        if (msg == sleep) {
            if (radio->getRadioMode() != Radio::RADIO_MODE_RECEIVER)
                throw cRuntimeError("Wake window too short or radio controlled externally");
            radio->setRadioMode(Radio::RADIO_MODE_SLEEP);
            return;
        }
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
        if (packet->hasBitError() || packet->getDataLength() != B(1))
            ++invalid;
        else if (packet->peekDataAsBytes()->getBytes().front() != address)
            ++wrong;
        else if (radio->getRadioMode() == Radio::RADIO_MODE_SLEEP) {
            emit(registerSignal("wake"), static_cast<intval_t>(address));
            radio->setRadioMode(Radio::RADIO_MODE_RECEIVER);
            scheduleAfter(duration, sleep);
        }
    }

    void finish() override
    {
        recordScalar("wrongAddress", wrong);
        recordScalar("invalidCalls", invalid);
    }

  public:
    ~AddressWakeController() override { cancelAndDelete(sleep); }
};

Define_Module(AddressWakeController);

class HarvestController : public SimpleModule, public power::IEpEnergyConsumer, public power::IEpEnergyGenerator
{
    power::IEpEnergyStorage *store = nullptr;
    std::vector<std::pair<simtime_t, double>> trace;
    size_t next = 0;
    cMessage *timer = nullptr;
    simtime_t last;
    bool powered = false;
    double input = 0, load = 0, shutdown = 0, restart = 0, initial = 0;
    double generated = 0, consumed = 0;

    int numInitStages() const override { return NUM_INIT_STAGES; }

    void initialize(int stage) override
    {
        SimpleModule::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            store = check_and_cast<power::IEpEnergyStorage *>(getModuleByPath(par("storageModule").stringValue()));
            auto tokens = cStringTokenizer(par("inputTrace").stringValue()).asVector();
            if (tokens.empty() || tokens.size() % 2)
                throw cRuntimeError("Expected time and power pairs");
            for (size_t i = 0; i < tokens.size(); i += 2) {
                auto time = SimTime::parse(tokens[i].c_str());
                auto watts = cValue::parseQuantity(tokens[i + 1].c_str(), "W");
                if ((i == 0 ? time != SIMTIME_ZERO : time <= trace.back().first) || !std::isfinite(watts) || watts < 0)
                    throw cRuntimeError("Expected increasing times from zero and nonnegative finite input");
                trace.emplace_back(time, watts);
            }
            timer = new cMessage("harvest or supply threshold");
        }
        else if (stage == INITSTAGE_APPLICATION_LAYER) {
            load = par("activeLoad");
            shutdown = par("shutdown");
            restart = par("restart");
            initial = store->getResidualEnergyCapacity().get();
            auto capacity = store->getNominalEnergyCapacity().get();
            if (!(std::isfinite(load) && load >= 0 && shutdown > 0 && shutdown < restart &&
                  restart <= capacity && std::isfinite(capacity) && initial >= 0 && initial <= capacity))
                throw cRuntimeError("Invalid load, storage capacity or shutdown/restart thresholds");
            powered = initial > shutdown;
            emit(registerSignal("powered"), powered);
            store->addEnergyConsumer(this);
            store->addEnergyGenerator(this);
            scheduleAt(SIMTIME_ZERO, timer);
        }
    }

    double integrate()
    {
        auto seconds = (simTime() - last).dbl();
        generated += seconds * input;
        consumed += seconds * getPowerConsumption().get();
        last = simTime();
        auto residual = store->getResidualEnergyCapacity().get();
        // Conservation on a dedicated store with zero load when off.
        emit(registerSignal("spill"), std::max(0., initial + generated - consumed - residual));
        return residual;
    }

    void handleMessage(cMessage *) override
    {
        auto residual = integrate();
        if (next < trace.size() && trace[next].first == simTime()) {
            input = trace[next++].second;
            emit(powerGenerationChangedSignal, input);
        }
        if (powered ? residual <= shutdown : residual >= restart) {
            powered = !powered;
            emit(registerSignal("powered"), powered);
            emit(powerConsumptionChangedSignal, getPowerConsumption().get());
        }
        auto when = next < trace.size() ? trace[next].first : SimTime::getMaxTime();
        auto net = input - getPowerConsumption().get();
        if ((powered && net < 0) || (!powered && net > 0)) {
            double seconds = ((powered ? shutdown : restart) - residual) / net;
            if (seconds < (when - simTime()).dbl())
                when = simTime() + std::max(SimTime::fromRaw(1), SimTime(seconds));
        }
        if (when < SimTime::getMaxTime())
            scheduleAt(when, timer);
    }

    void finish() override
    {
        auto residual = integrate();
        recordScalar("residualJ", residual);
        recordScalar("spillJ", std::max(0., initial + generated - consumed - residual));
        recordScalar("consumedJ", consumed);
        recordScalar("generatedJ", generated);
    }

  public:
    power::IEnergySource *getEnergySource() const override { return store; }
    power::IEnergySink *getEnergySink() const override { return store; }
    power::W getPowerConsumption() const override { return power::W(powered ? load : 0); }
    power::W getPowerGeneration() const override { return power::W(input); }
    ~HarvestController() override { cancelAndDelete(timer); }
};

Define_Module(HarvestController);

} // namespace inet
