// SPDX-License-Identifier: LGPL-3.0-or-later

#include "../../../tests/protocol/vdes/VdeSatBulletinTestSupport.h"

namespace inet::vdes::test {

class FeedbackProbe : public cSimpleModule, public cListener
{
  protected:
    int trial = 0;
    size_t delivered = 0;
    IRadioMedium *medium = nullptr;
    IRadio *receiver[2];
    VdeSatSocketProbe *sender[2], *peer[2], *satellite, *ship;

    using cListener::finish;
    using cListener::receiveSignal;

    std::ostream& log(const char *event)
    {
        return std::cout << "Feedback " << trial << " " << event << " " << simTime() << " ";
    }

    void initialize() override
    {
        trial = par("trial");
        auto network = getParentModule();
        auto radioMedium = network->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        auto app = [&](int index, const char *name) {
            return check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("vessel", index)->getSubmodule(name));
        };
        for (int k = 0; k < 2; k++) {
            sender[k] = app(1 + 2 * k, "terApp");
            peer[k] = app(2 + 2 * k, "terApp");
            receiver[k] = check_and_cast<IRadio *>(peer[k]->getParentModule()->getSubmodule("terRadio")->getSubmodule("receiver", 3));
        }
        ship = app(0, "satApp");
        auto station = network->getSubmodule("satellite");
        satellite = check_and_cast<VdeSatSocketProbe *>(station->getSubmodule("satApp"));
        auto mac = station->getSubmodule("satMac");
        mac->subscribe("downlinkDecision", this);
        mac->subscribe("terrestrialReport", this);
        log("start") << par("access").intValue() << " " << mac->par("downlinkPolicy").stringValue() << " "
                     << cStringTokenizer(mac->par("monitoredTerrestrialRadios").stringValue()).asVector().size()
                     << " " << mac->par("reportLossProbability").doubleValue() << "\n";
        for (int period = 0; period < 3; ++period) {
            // At a cycle boundary let the MAC expire the old request and
            // deliver its result before checking and submitting the next one.
            auto submit = new cMessage("submit segment", 30 + period);
            auto check = new cMessage("check segment", 40 + period);
            submit->setSchedulingPriority(100);
            check->setSchedulingPriority(90);
            scheduleAt(100 + 60 * period, submit);
            scheduleAt(160 + 60 * period, check);
            for (int j = 0; j < 8; ++j)
                scheduleAt(120 + 60 * period + 2 * j, new cMessage("submit short data", 1 + 8 * period + j));
        }
    }

    void handleMessage(cMessage *timer) override
    {
        int kind = timer->getKind();
        delete timer;
        if (kind <= 24) {
            for (int k = 0; k < 2; k++)
                sender[k]->submit(244001003 + 2 * k, 17, false, kind);
        }
        else if (kind < 40) {
            std::vector<uint8_t> payload(900);
            for (size_t i = 0; i < payload.size(); ++i)
                payload[i] = (i + kind - 30) % 251;
            satellite->submitSegment(244001001, payload, simTime() + 60);
        }
        else {
            const size_t period = kind - 40;
            requireBulletin(satellite->results.size() == period + 1, "Missing satellite outcome");
            const auto& [id, status, time] = satellite->results.back();
            requireBulletin(id == period + 1, "Wrong satellite request");
            if (status == VDE_INTERRUPTED || status == VDE_EXPIRED) {
                requireBulletin(ship->segments.size() == delivered, "Unconfirmed delivery");
                log(status == VDE_EXPIRED ? "expired" : "interrupt") << id << " " << time << "\n";
                return;
            }
            ++delivered;
            requireBulletin(status == VDE_SUCCESS && ship->segments.size() == delivered && time > ship->segmentReceiptTime,
                "Missing satellite confirmation or delivery");
            const auto& [source, target, bytes] = ship->segments.back();
            requireBulletin(source == 1 && target == 244001001 && bytes.size() == 900, "Wrong satellite payload");
            for (size_t i = 0; i < bytes.size(); ++i)
                requireBulletin(bytes[i] == (i + period) % 251, "Corrupt segment");
            log("segment") << id << " " << time << " " << ship->segmentReceiptTime << "\n";
        }
    }

    void receiveSignal(cComponent *, simsignal_t signal, const char *reason, cObject *details) override
    {
        if (signal == registerSignal("downlinkDecision")) {
            auto decision = check_and_cast<VdeSatDownlinkDecision *>(details);
            log("decision") << decision->requestId << " " << decision->stage << " " << reason << " " << decision->share
                            << " " << decision->age.value_or(SimTime(-1)) << " " << decision->confidence << "\n";
        }
        else {
            auto report = check_and_cast<VdeSatReport *>(details);
            const auto radio = getSimulation()->getModule(report->radioId);
            const int k = dynamic_cast<IRadio *>(radio) == receiver[0] ? 0 : 1;
            requireBulletin(dynamic_cast<IRadio *>(radio) == receiver[k], "Feedback from unknown radio");
            log("report") << k << " " << reason << " " << report->observed << " " << report->watts << " " << report->decoded << "\n";
        }
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        const auto protocol = packet->getTag<PacketProtocolTag>()->getProtocol();
        if (protocol == &ter::vdeTerProtocol) {
            const auto data = dynamicPtrCast<const VdeTerShortData>(decodeVdeTerFrame(*packet));
            requireBulletin(data && data->getPayloadArraySize() == 17 && band->getCenterFrequency() == Hz(161837500) &&
                band->getBandwidth() == Hz(100000), "Unexpected terrestrial transmission");
            const int k = data->getSourceId() == 244001002 ? 0 : 1;
            requireBulletin(data->getSourceId() == 244001002 + 2 * k && data->getDestinationId() == 244001003 + 2 * k,
                "Unexpected terrestrial pair");
            const auto arrival = medium->getArrival(receiver[k], tx);
            const auto signal = check_and_cast<const ScalarReceptionAnalogModel *>(medium->getReception(receiver[k], tx)->getAnalogModel());
            log("tx") << k << " " << int(data->getPayload(0)) << " " << arrival->getStartTime() << " " << arrival->getEndTime()
                      << " " << band->getPower().get() << " " << signal->getPower().get() << "\n";
        }
        if (protocol == &vdeSatProtocol && packet->getDataLength() == B(39)) {
            const auto grant = dynamicPtrCast<const VdeSatAllocation>(decodeVdeSatFrame(32, *packet));
            if (grant && grant->getShips(0) == 244001001)
                log("grant") << int(grant->getLinkIds(0)) << "\n";
        }
        if (protocol == &vdeSatProtocol && (packet->getDataLength() == B(2640) || packet->getDataLength() == B(597))) {
            const int mode = packet->getDataLength() == B(2640) ? 28 : 25;
            requireBulletin(band->getPower() == W(3.125) && band->getCenterFrequency() == Hz(mode == 28 ? 161837500 : 161912500),
                "Unexpected satellite band or power");
            for (int k = 0; k < 2; k++) {
                const auto arrival = medium->getArrival(receiver[k], tx);
                const auto signal = check_and_cast<const ScalarReceptionAnalogModel *>(medium->getReception(receiver[k], tx)->getAnalogModel());
                log("burst") << k << " " << mode << " " << tx->getStartPosition().z << " " << arrival->getStartTime() << " "
                             << arrival->getEndTime() << " " << signal->getPower().get() << "\n";
            }
        }
    }

    void finish() override
    {
        requireBulletin(ship->segments.size() == delivered && satellite->results.size() == 3, "Unexpected satellite counts");
        verifyTerrestrial();
        log("end") << delivered << "\n";
    }

    void verifyTerrestrial()
    {
        for (int k = 0; k < 2; k++) {
            requireBulletin(sender[k]->results.size() == 24, "Missing terrestrial results");
            for (const auto& result : sender[k]->results)
                requireBulletin(std::get<1>(result) == VDE_SUCCESS, "Failed terrestrial submission");
            for (size_t i = 0; i < peer[k]->delivered.size(); ++i) {
                const auto& [source, target, bytes] = peer[k]->delivered[i];
                requireBulletin(source == 244001002 + 2 * k && target == 244001003 + 2 * k && bytes.size() == 17 &&
                    bytes == std::vector<uint8_t>(17, bytes.front()), "Incorrect terrestrial payload");
                log("rx") << k << " " << int(bytes.front()) << " " << peer[k]->terrestrialReceipts.at(i) << "\n";
            }
        }
    }
};

Define_Module(FeedbackProbe);

} // namespace inet::vdes::test
