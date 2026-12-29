// SPDX-License-Identifier: LGPL-3.0-or-later
#include "FeedbackProbe.h"

namespace inet::vdes::test {

class OverlapProbe : public FeedbackProbe
{
  protected:
    VdeSatSocketProbe *stations[2], *ships[2];
    int count;

    using FeedbackProbe::receiveSignal;
    using FeedbackProbe::finish;

    void initialize() override
    {
        FeedbackProbe::initialize();
        auto app = [](cModule *node) { return check_and_cast<VdeSatSocketProbe *>(node->getSubmodule("satApp")); };
        stations[0] = satellite;
        stations[1] = app(getParentModule()->getSubmodule("other"));
        ships[0] = ship;
        ships[1] = app(getParentModule()->getSubmodule("vessel", 5));
        count = par("arm").intValue() == 0 ? 1 : 2;
        log("arm") << par("arm").intValue() << "\n";
    }

    void handleMessage(cMessage *timer) override
    {
        auto kind = timer->getKind();
        if (kind <= 24)
            return FeedbackProbe::handleMessage(timer);
        delete timer;
        for (int i = 0; i < count; ++i)
            processRequest(i, kind);
    }

    void processRequest(int i, int kind)
    {
        if (kind < 40) {
            stations[i]->submitSegment(244001001 + 5 * i, std::vector<uint8_t>(900, kind + i * 10), simTime() + 60);
            return;
        }
        requireBulletin(stations[i]->results.size() == size_t(kind - 39), "Missing satellite result");
        const auto& [id, status, time] = stations[i]->results.back();
        requireBulletin(id == size_t(kind - 39) && (status == VDE_SUCCESS || status == VDE_EXPIRED || status == VDE_INTERRUPTED),
            "Unexpected request or outcome");
        log("outcome") << i << " " << id << " " << (status == VDE_SUCCESS) << " " << time << "\n";
    }

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        auto packet = tx->getPacket();
        if (packet->getTag<PacketProtocolTag>()->getProtocol() != &vdeSatProtocol)
            return FeedbackProbe::receiveSignal(source, signal, value, details);
        if (packet->getDataLength() != B(2640) && packet->getDataLength() != B(597))
            return;
        auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        auto node = radio->getParentModule()->getParentModule();
        int i = node == stations[0]->getParentModule() ? 0 : 1;
        requireBulletin(i < count && node == stations[i]->getParentModule(), "Unknown data transmitter");
        auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        int mode = packet->getDataLength() == B(2640) ? 28 : 25;
        requireBulletin(band->getCenterFrequency() == Hz(mode == 28 ? 161837500 : 161912500), "Wrong band");
        for (int k = 0; k < 2; ++k) {
            auto arrival = medium->getArrival(receiver[k], tx);
            auto power = check_and_cast<const ScalarReceptionAnalogModel *>(medium->getReception(receiver[k], tx)->getAnalogModel());
            log("air") << i << " " << k << " " << mode << " " << tx->getStartPosition().z << " "
                       << arrival->getStartTime() << " " << arrival->getEndTime() << " "
                       << band->getPower().get() << " " << power->getPower().get() << "\n";
        }
    }

    void finish() override
    {
        verifyTerrestrial();
        for (int i = 0; i < 2; ++i) {
            requireBulletin(stations[i]->results.size() == (i < count ? 3 : 0), "Request count changed");
            for (auto& [source, target, bytes] : ships[i]->segments) {
                requireBulletin(source == unsigned(i + 1) && target == unsigned(244001001 + 5 * i) && bytes.size() == 900 &&
                    bytes == std::vector<uint8_t>(900, bytes.front()), "Incorrect downlink");
                log("delivery") << i << " " << int(bytes.front()) - 29 - 10 * i << "\n";
            }
        }
        log("end") << count << "\n";
    }
};

Define_Module(OverlapProbe);

} // namespace inet::vdes::test
