// SPDX-License-Identifier: LGPL-3.0-or-later
#include "OverlapProbe.h"

namespace inet::vdes::test {

class PassProbe : public OverlapProbe
{
    using OverlapProbe::receiveSignal;
    using OverlapProbe::finish;
    int offset;
    int extra;
    VdeSatSocketProbe *offered[2], *received[2];
    IRadio *radios[2];

    void initialize() override
    {
        OverlapProbe::initialize();
        offset = par("offset").intValue();
        extra = par("extra").intValue();
        auto app = [&](int index) {
            return check_and_cast<VdeSatSocketProbe *>(getParentModule()->getSubmodule("vessel", index)->getSubmodule("terApp"));
        };
        for (int k = 0; k < extra; ++k) {
            offered[k] = app(6 + k * 2);
            received[k] = app(7 + k * 2);
            radios[k] = check_and_cast<IRadio *>(received[k]->getParentModule()->getSubmodule("terRadio")->getSubmodule("receiver", 3));
        }
        log("pass") << offset << " " << extra << " " << par("track").intValue() << "\n";
    }

    void handleMessage(cMessage *timer) override
    {
        int kind = timer->getKind();
        if (kind <= 24) {
            for (int k = 0; k < extra; ++k)
                offered[k]->submit(244001008 + 2 * k, 17, false, kind);
            OverlapProbe::handleMessage(timer);
        }
        else if (!offset || count == 1)
            OverlapProbe::handleMessage(timer);
        else if (kind < 60) {
            processRequest(0, kind);
            // Preserve the check-before-submit priority at period boundaries.
            timer->setKind(kind + 30);
            scheduleAfter(offset, timer);
        }
        else {
            processRequest(1, kind - 30);
            delete timer;
        }
    }

    void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override
    {
        const auto tx = check_and_cast<const ITransmission *>(value);
        auto packet = tx->getPacket();
        auto protocol = packet->getTag<PacketProtocolTag>()->getProtocol();
        if (protocol == &ter::vdeTerProtocol) {
            auto data = dynamicPtrCast<const VdeTerShortData>(decodeVdeTerFrame(*packet));
            requireBulletin(data != nullptr, "Expected short data");
            for (int k = 0; k < extra; ++k)
                if (data->getSourceId() == 244001007u + 2 * k) {
                    requireBulletin(data->getDestinationId() == data->getSourceId() + 1 && data->getPayloadArraySize() == 17,
                        "Wrong unmonitored destination");
                    auto arrival = medium->getArrival(radios[k], tx);
                    log("offer") << k + 2 << " " << int(data->getPayload(0)) << " " << arrival->getStartTime()
                                 << " " << arrival->getEndTime() << "\n";
                    return;
                }
        }
        OverlapProbe::receiveSignal(source, signal, value, details);
        if (protocol != &vdeSatProtocol || (packet->getDataLength() != B(2640) && packet->getDataLength() != B(597)))
            return;
        auto radio = check_and_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        int station = radio->getParentModule()->getParentModule() == stations[0]->getParentModule() ? 0 : 1;
        const auto& position = tx->getStartPosition();
        log("position") << station << " " << position.x << " " << position.y << " " << position.z << "\n";
        for (int k = 0; k < extra; ++k) {
            auto arrival = medium->getArrival(radios[k], tx);
            log("exposure") << station << " " << k + 2 << " " << arrival->getStartTime() << " " << arrival->getEndTime() << "\n";
        }
    }

    void finish() override
    {
        for (int k = 0; k < extra; ++k) {
            requireBulletin(offered[k]->results.size() == 24, "Missing unmonitored transmission");
            for (const auto& result : offered[k]->results)
                requireBulletin(std::get<1>(result) == VDE_SUCCESS, "Failed unmonitored transmission");
            size_t index = 0;
            for (const auto& [source, target, bytes] : received[k]->delivered) {
                requireBulletin(source == 244001007u + 2 * k && target == source + 1 && bytes.size() == 17 &&
                    bytes == std::vector<uint8_t>(17, bytes.front()), "Wrong unmonitored payload");
                log("rx") << k + 2 << " " << int(bytes.front()) << " " << received[k]->terrestrialReceipts.at(index++) << "\n";
            }
        }
        OverlapProbe::finish();
    }
};

Define_Module(PassProbe);

} // namespace inet::vdes::test
