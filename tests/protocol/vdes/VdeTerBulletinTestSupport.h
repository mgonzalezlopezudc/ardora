// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERBULLETINTESTSUPPORT_H
#define __INET_VDETERBULLETINTESTSUPPORT_H

#include <functional>

#include "VdeTerShortTestSupport.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"

#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/ais/AisMac.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeTerMac.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::vdes::test {

using namespace units::values;
using namespace physicallayer;
using namespace ter;

class VdeTerBulletinProbe : public cSimpleModule, public cListener
{
  private:
    struct Burst
    {
        std::string node;
        std::string packet;
        simtime_t start;
    };

    VdeTerMac *ship = nullptr;
    IRadioMedium *medium = nullptr;
    cMessage *action = nullptr;
    std::map<simtime_t, std::function<void()>> actions;
    std::vector<Burst> bursts;
    std::string scenario;
    int variant = 0;
    int boardBursts = 0;
    int checks = 0;
    int mobileBursts = 0;
    int observedVersion = -1;
    int transitionChecks = 0;
    std::vector<bool> verdicts;

    uint64_t request = 0;
    VdeTerSocketProbe *sender = nullptr;
    VdesSlotClock relative;

    static void copySignature(VdeTerBulletin& board, const std::string& hex)
    {
        if (hex.size() != 2 * board.authentication.size())
            throw cRuntimeError("Invalid P1363 test vector length");
        for (size_t i = 0; i < board.authentication.size(); i++)
            board.authentication[i] = std::stoul(hex.substr(2 * i, 2), nullptr, 16);
    }

    // Independent P-256/SHA-256 signatures over the network-order board identity and
    // Table 43 fields 1–7. Only the matching public certificate is in the fixture.
    static void setSignature(VdeTerBulletin& board, bool initial)
    {
        board.certificate = {0x88, 0x93, 0xe8, 0xe6, 0x39, 0x42};
        const char *hex = initial ?
            "10bc66fecd08deb6d64479be8806abefc592d271289e797c2acb06443290c92cc3261c9e4d6867888c909a9b091262bd984ee672e9b563aa97c0b147287793cb" :
            "cfe51cb8d52f0b6504b6a8942156282934d1aa1b352d063950f89c23f61c1e41ec33e502bf45f2c6da955f0e586eb293afec529606a65e6e94e0c2691a661fc5";
        copySignature(board, hex);
    }

    // Independent Python cryptography ECDSA/SHA-256 vectors for profiles.pem.
    // The signed input is the seven identity bytes and the Table 43 fields
    // through the fingerprint. P1363 stores r and s as two 32-byte integers.
    static void setProfileSignature(VdeTerBulletin& board)
    {
        board.certificate = {0x16, 0xfc, 0x48, 0x00, 0xbb, 0xf0};
        const char *hex = board.duplex ?
            "7c82b6aaaa8de06b2424138aefdbac7e1b75dab2c315e6eb0c5d404c393d3597108849e3fca2bdfad523c5852bcc23aaf20f905f50735d63d687c1c904a59b0b" : board.sharingSimplex ?
            "5f1c7b191fc64124360753ea1190e2416ccf493f7bc4c7ec7441fba92fa87d50c13af6ac3e20d0b02e63aefb2786f0c2f0b4b30edfd36fdad01a8cec110b1964" :
            "faf28ae7bc3e63b3dfb3f76c563396d63b005c3c907ca1bdd302e1a3fcbb68a37c01f2f017886612372c8a35c806d1b20d5d03e30e68aeffe9fd11977a47560a";
        copySignature(board, hex);
    }

    void submitFragment(uint16_t version, int index, const std::vector<uint8_t>& bytes, int fault)
    {
        Ptr<const VdeTerMessage> message;
        if (index == 0) {
            auto first = makeShared<VdeTerTbbStart>();
            first->setSourceId(244000003);
            first->setControllerId(7);
            first->setVersion(version);
            first->setFragmentCount(fault == 3 ? 3 : 4);
            first->setPayloadArraySize(38);
            for (int i = 0; i < 38; i++)
                first->setPayload(i, bytes[i]);
            first->setChunkLength(B(50));
            message = first;
        }
        else {
            const int offset = 38 + (index - 1) * 39;
            const auto size = index == 3 ? int(bytes.size()) - offset : index == 1 && fault == 4 ? 38 : 39;
            auto continuation = makeShared<VdeTerTbbContinuation>();
            continuation->setMessageType(index == 3 ? 22 : 21);
            continuation->setSourceId(244000003);
            continuation->setControllerId(7);
            continuation->setVersion(version);
            continuation->setFragmentNumber(index);
            continuation->setPayloadArraySize(size);
            for (int i = 0; i < size; i++)
                continuation->setPayload(i, bytes[offset + i]);
            continuation->setChunkLength(B(11 + size));
            message = continuation;
        }
        // Challenge each BBSC with a valid short-data frame. Separately
        // try both incompatible message and Link ID combinations at encoding.
        enum { LOWER_BOARD, UPPER_BOARD, LOWER_DATA, UPPER_DATA, DATA_ON_11, BOARD_ON_17 };
        const int control = scenario == "channels" && index == 0 ? variant : LOWER_BOARD;
        if (control == LOWER_DATA || control == UPPER_DATA || control == DATA_ON_11) {
            auto data = makeShared<VdeTerShortData>();
            data->setSourceId(244000003);
            data->setDestinationId(244001001);
            data->setPayloadArraySize(3);
            data->setChunkLength(B(15));
            message = data;
        }
        const int linkId = control == LOWER_DATA || control == UPPER_DATA || control == BOARD_ON_17 ? 17 : 11;
        auto encoded = encodeVdeTerFrame(linkId, message);
        if (fault == 6 && index == 1) {
            auto bytes = encoded->getBytes();
            bytes.back() ^= 1;
            encoded = makeShared<BytesChunk>(bytes);
        }
        auto packet = new Packet("Scripted VDE-TER bulletin", encoded);
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        auto band = packet->addTag<SignalBandReq>();
        const bool lower = scenario == "dualLeg" ? (version == 10 || version == 13 || version == 14) :
            scenario == "channels" && (variant == LOWER_BOARD || variant == LOWER_DATA);
        band->setCenterFrequency(getVdeTerBbscFrequency(lower ? VdeTerLeg::LOWER : VdeTerLeg::UPPER));
        band->setBandwidth(Hz(25000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, "scriptedOut");
    }

    void addBoard(int frame, uint16_t version, const VdeTerBulletin& board, int fault)
    {
        auto bytes = board.encode();
        if (fault == 5)
            bytes[6] = 5;
        // The first fragment uses k=2, with the remaining positions in the next frame.
        const std::array<int, 4> starts{12, 90, 96, 102};
        for (size_t i = 0; i < starts.size(); i++)
            if (fault == 0 || fault > 2 || static_cast<int>(i) != fault)
                actions.emplace(relative.atSlot(frame * 90 + starts[i]),
                    [this, version, i, bytes, fault]() { submitFragment(version, i, bytes, fault); });
    }

    void expect(double time, int version, bool tx)
    {
        actions.emplace(SimTime(time), [this, version, tx]() {
            const auto board = ship->getActiveBoard();
            if (version == -1 ? board != nullptr : board == nullptr || std::get<2>(board->identity) != version)
                throw cRuntimeError("Unexpected active bulletin at %s, expected version %d",
                    simTime().str().c_str(), version);
            if (ship->permitsMobileTransmission() != tx)
                throw cRuntimeError("Unexpected bulletin mobile Tx permission");
            checks++;
        });
    }

    void expectReceptionVersion()
    {
        const auto now = simTime();
        const auto first = relative.atSlot(variant == 0 ? 180 : 450);
        const int expected = now < first ? -1 : now < SimTime(21600, SIMTIME_MS) ? 1 :
            now < SimTime(31200, SIMTIME_MS) ? 2 : now < SimTime(90) ? 3 :
            now < SimTime(91200, SIMTIME_MS) ? -1 : 2;
        const auto board = ship->getActiveBoard();
        const int actual = board ? std::get<2>(board->identity) : -1;
        if (actual != expected || ship->permitsMobileTransmission() != (expected == 1 || expected == 2))
            throw cRuntimeError("Received terrestrial bulletin version %d at %s, expected %d", actual, now.str().c_str(), expected);
        ++transitionChecks;
    }

    void submitAis(bool ship = false)
    {
        auto ais = check_and_cast<ais::AisMac *>(getParentModule()->getSubmodule(ship ? "ship" : "shore")->getSubmodule("aisMac"));
        auto message = makeShared<ais::AisBaseStationReport>();
        message->setMmsi(ship ? 244001001 : 244000001);
        message->setLatitude(31200000);
        message->setLongitude(2700000);
        sendDirect(new Packet("Competing AIS report", message), ais->gate("scriptedIn"));
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        scenario = par("scenario").stdstringValue();
        variant = par("variant");
        auto network = getParentModule();
        ship = check_and_cast<VdeTerMac *>(network->getSubmodule("ship")->getSubmodule("terMac"));
        auto radioMedium = network->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        if (scenario == "channels") {
            sender = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("ship")->getSubmodule("terApp"));
            VdeTerBulletin board;
            board.lifetimeMinutes = 3;
            addBoard(0, 10 + variant, board, 0);
            expect(3, -1, false);
            expect(5, 10 + variant, true);
            actions.emplace(SimTime(6), [this]() { request = sender->submit(244000003, 6, false, SimTime(23)); });
        }
        else if (scenario == "dualLeg") {
            VdeTerBulletin board;
            board.lifetimeMinutes = 3;
            board.priority = 2;
            addBoard(0, 10, board, 0);   // Lower valid.
            addBoard(3, 11, board, 6);   // Upper bad CRC.
            addBoard(6, 12, board, 0);   // Upper valid.
            addBoard(9, 13, board, 6);   // Lower bad CRC.
            addBoard(12, 14, board, 0);  // Lower valid.
            expect(5, 10, true);
            expect(12.1, 10, true);
            expect(19.3, 12, true);
            expect(26.5, 12, true);
            expect(33.7, 14, true);
        }
        else if (scenario == "priorityVersions") {
            sender = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("ship")->getSubmodule("terApp"));
            VdeTerBulletin preferred, other;
            preferred.startSeconds = other.startSeconds = 20;
            preferred.priority = 1;
            preferred.lifetimeMinutes = 1;
            other.priority = 3;
            other.lifetimeMinutes = 3;
            other.mobileTransmit = false;
            addBoard(variant == 0 ? 0 : 3, 10, preferred, 0);
            addBoard(variant == 0 ? 3 : 0, 20, other, 0);
            expect(19.9, -1, false);
            expect(20.5, -1, false);
            expect(22, 10, true);
            expect(82, 20, false);
            actions.emplace(SimTime(23), [this] { request = sender->submit(244000003, 6, false, SimTime(43)); });
        }
        else if (scenario == "authentication") {
            ship->subscribe("bulletinVerification", this);
            sender = check_and_cast<VdeTerSocketProbe *>(network->getSubmodule("ship")->getSubmodule("terApp"));
            VdeTerBulletin board;
            board.lifetimeMinutes = 3;
            board.priority = 2;
            if (variant >= 7)
                setProfileSignature(board);
            else if (variant >= 3)
                setSignature(board, true);
            addBoard(0, 1, board, 0);
            expect(5, 1, true);
            if (variant != 0 && variant != 13) {
                board.startSeconds = 20;
                board.priority = 1;
                board.mobileTransmit = false;
                if (variant == 2) {
                    board.certificate.front() = 0xab;
                    board.authentication.fill(0);
                }
                else if (variant == 5) {
                    board.certificate.fill(0);
                    board.authentication.fill(0);
                }
                else if (variant >= 7) {
                    board.sharingSimplex = variant < 10;
                    board.duplex = !board.sharingSimplex;
                    setProfileSignature(board);
                    if (variant == 8 || variant == 11)
                        board.authentication.front() ^= 1;
                    if (variant == 9)
                        board.lifetimeMinutes++;
                    if (variant == 12)
                        board.upperShortDataLimit++;
                    if (variant == 14)
                        board.certificate.back() ^= 1;
                }
                else if (variant >= 3) {
                    setSignature(board, false);
                    if (variant == 4)
                        board.authentication.back() ^= 1;
                }
                addBoard(6, variant == 6 ? 3 : 2, board, 0);
            }
            expect(20.5, 1, true);
            actions.emplace(SimTime(22), [this]() {
                const auto board = ship->getActiveBoard();
                if (board)
                    observedVersion = std::get<2>(board->identity);
                if (variant >= 7 && (!board || board->value.duplex != (variant == 10) ||
                        board->value.sharingSimplex != (variant == 7)))
                    throw cRuntimeError("Unexpected active channel map after signed bulletin");
                if ((observedVersion != 1 && observedVersion != 2) ||
                    ship->permitsMobileTransmission() != (observedVersion == 1))
                    throw cRuntimeError("Inconsistent bulletin selection and mobile permission");
                checks++;
            });
            actions.emplace(SimTime(64), [this]() { request = sender->submit(244000003, 6, false, SimTime(85)); });
        }
        else if (scenario == "reception") {
            network->getSubmodule("ship")->getSubmodule("terRadio")->subscribe("packetSentToUpper", this);
            const auto tick = SimTime::fromRaw(1);
            // A complete board first becomes eligible at a TDMA frame
            // boundary. Expiry can occur between frames.
            for (int frame = 1; frame <= 38; ++frame) {
                const auto boundary = relative.atSlot(90 * frame);
                actions.emplace(boundary - tick, [this] { expectReceptionVersion(); });
                actions.emplace(boundary + tick, [this] { expectReceptionVersion(); });
            }
            actions.emplace(SimTime(90) - tick, [this] { expectReceptionVersion(); });
            actions.emplace(SimTime(90) + tick, [this] { expectReceptionVersion(); });
            VdeTerBulletin board;
            board.lifetimeMinutes = 3;
            board.priority = 2;
            addBoard(0, 1, board, variant);
            expect(3, -1, false);
            expect(5, variant == 0 ? 1 : -1, variant == 0);
            addBoard(3, 1, board, 0);
            expect(12.1, 1, true);
            board.startSeconds = 20;
            board.priority = 1;
            addBoard(6, 2, board, 0);
            expect(20.5, 1, true);
            expect(22, 2, true);
            board.startSeconds = 30;
            board.lifetimeMinutes = 1;
            board.priority = 0;
            board.mobileTransmit = false;
            addBoard(9, 3, board, 0);
            expect(30.5, 2, true);
            expect(32, 3, false);
            expect(90.5, -1, false);
            expect(91.5, 2, true);
        }
        else if (scenario == "area") {
            expect(4.9, 1, true);
            expect(5.5, -1, false);
        }
        else {
            if (variant == 1)
                actions.emplace(relative.atSlot(12), [this]() { submitAis(); });
            if (variant == 2)
                actions.emplace(relative.atSlot(20), [this]() { submitAis(true); });
            expect(4.9, variant == 1 ? -1 : 1, variant != 1);
        }
        action = new cMessage("VDE-TER fixture action");
        scheduleAt(actions.begin()->first, action);
    }

    virtual void handleMessage(cMessage *) override
    {
        auto next = actions.extract(actions.begin());
        next.mapped()();
        if (!actions.empty())
            scheduleAt(actions.begin()->first, action);
    }

    virtual void receiveSignal(cComponent *, simsignal_t, bool verified, cObject *) override
    {
        verdicts.push_back(verified);
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        if (signal == registerSignal("packetSentToUpper")) {
            const auto packet = check_and_cast<const Packet *>(value);
            if (packet->isName("Scripted VDE-TER bulletin")) {
                Enter_Method_Silent();
                const auto time = simTime() + SimTime::fromRaw(1);
                actions.emplace(time, [this] { expectReceptionVersion(); });
                if (!action->isScheduled() || action->getArrivalTime() > time)
                    rescheduleAt(time, action);
            }
            return;
        }
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
        auto node = findContainingNode(radio);
        if (scenario == "dualLeg" && tx->getPacket()->isName("Scripted VDE-TER bulletin")) {
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            const auto bytes = tx->getPacket()->peekDataAsBytes()->getBytes();
            const std::array<int, 4> expectedTypes{20, 21, 21, 22};
            const auto group = boardBursts / 4;
            const bool lower = group == 0 || group == 3 || group == 4;
            if (group >= 5 || bytes.at(0) != 11 || bytes.at(1) != expectedTypes.at(boardBursts % 4) ||
                analog->getBandwidth() != Hz(25000) || analog->getCenterFrequency() != Hz(lower ? 157200000 : 161800000))
                throw cRuntimeError("An alternating bulletin leg used the wrong Link ID, message or RF band");
            const bool corrupted = (group == 1 || group == 3) && boardBursts % 4 == 1;
            if (bool(decodeVdeTerFrame(*tx->getPacket())) == corrupted)
                throw cRuntimeError("Bulletin corruption control did not match the independent wire stimulus");
            ++boardBursts;
        }
        if (scenario == "channels") {
            const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
            const auto frequency = analog->getCenterFrequency();
            if (frequency == Hz(157200000) || frequency == Hz(161800000)) {
                if (tx->getPacket()->peekAtFront<BytesChunk>(B(1))->getByte(0) != 11)
                    throw cRuntimeError("BBSC requires Link ID 11");
                const auto bulletin = decodeVdeTerFrame(*tx->getPacket());
                if (!bulletin || bulletin->getMessageType() < 20 || bulletin->getMessageType() > 22)
                    throw cRuntimeError("BBSC requires a bulletin fragment");
            }
        }
        if (scenario == "channels" || scenario == "authentication" || scenario == "priorityVersions") {
            const auto frame = decodeVdeTerFrame(*tx->getPacket());
            if (scenario == "channels" && frame && frame->getMessageType() >= 20 && frame->getMessageType() <= 22) {
                const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                constexpr std::array<int, 4> types{20, 21, 21, 22};
                if (analog->getCenterFrequency() != Hz(variant == 0 ? 157200000 : 161800000) ||
                    analog->getBandwidth() != Hz(25000) || frame->getSourceId() != 244000003 ||
                    frame->getMessageType() != types.at(boardBursts))
                    throw cRuntimeError("Unexpected bulletin fragment, source or channel");
                ++boardBursts;
            }
            const auto data = dynamicPtrCast<const VdeTerShortData>(frame);
            if (data && node && std::string(node->getName()) == "ship") {
                if (data->getMessageType() != 93 || data->getSourceId() != 244001001 ||
                    data->getDestinationId() != 244000003 || data->getPayloadArraySize() != 6 ||
                    tx->getStartTime() < SimTime(scenario == "channels" ? 6 : scenario == "priorityVersions" ? 23 : 64) ||
                    tx->getStartTime() >= SimTime(scenario == "channels" ? 23 : scenario == "priorityVersions" ? 43 : 85))
                    throw cRuntimeError("Unexpected mobile short data");
                const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                const auto offset = relative.slotAt(tx->getStartTime()) % 90;
                if (analog->getCenterFrequency() != Hz(157237500) || analog->getBandwidth() != Hz(100000) ||
                    offset % 6 || offset < 18 || offset > 48)
                    throw cRuntimeError("Mobile did not use controlled simplex RAC after bulletin acquisition");
                mobileBursts++;
            }
        }
        bursts.push_back({node == nullptr ? "" : node->getName(), tx->getPacket()->getName(), tx->getStartTime()});
    }

    virtual void finish() override
    {
        if (scenario == "reception" && transitionChecks != (variant == 1 || variant == 2 ? 93 : 94))
            throw cRuntimeError("Missing terrestrial bulletin transition checks, observed %d", transitionChecks);
        if (scenario == "equipment") {
            const auto count = [&](const char *node, const char *packet) {
                return std::count_if(bursts.begin(), bursts.end(), [&](const Burst& burst) {
                    return burst.node == node && burst.packet == packet && burst.start < SimTime(4);
                });
            };
            // The ship must first listen in slot 12. In the last run its own
            // AIS transmission takes slot 20, leaving slot 25 for queued ASM.
            const bool asmInSlot = std::any_of(bursts.begin(), bursts.end(), [&](const Burst& burst) {
                return burst.node == "ship" && burst.packet == "ASM broadcast" && burst.start == relative.atSlot(variant == 2 ? 25 : 20);
            });
            if (variant == 2 && std::none_of(bursts.begin(), bursts.end(), [&](const Burst& burst) {
                    return burst.node == "ship" && burst.packet == "AIS VHF burst" && burst.start == relative.atSlot(20);
                }))
                throw cRuntimeError("Missing local AIS competitor in slot 20");
            if (count("shore", "VDE-TER bulletin") != (variant == 1 ? 3 : 4) ||
                count("shore", "AIS VHF burst") != (variant == 1) || count("ship", "ASM broadcast") != 1 ||
                !asmInSlot)
                throw cRuntimeError("Equipment RF did not respect the bulletin and AIS intervals");
        }
        if (scenario == "authentication") {
            const bool permitted = observedVersion == 1;
            if (sender->outcomes.size() != 1 || !sender->outcomes.count(request) ||
                (sender->outcomes.at(request).first == VDE_SUCCESS) != permitted ||
                mobileBursts != (permitted ? 1 : 0))
                throw cRuntimeError("Bulletin variant %d produced %d mobile transmissions and %zu results",
                        variant, mobileBursts, sender->outcomes.size());
            std::vector<bool> expectedVerdicts;
            const bool validSignedUpdate = variant == 3 || variant == 7 || variant == 10;
            if (variant == 13)
                expectedVerdicts = {true};
            else if (variant >= 3)
                expectedVerdicts = {true, validSignedUpdate};
            else if (variant == 2)
                expectedVerdicts = {false};
            if (verdicts != expectedVerdicts)
                throw cRuntimeError("Wrong bulletin verification sequence in variant %d", variant);
            if (observedVersion != (variant == 1 || validSignedUpdate ? 2 : 1))
                throw cRuntimeError("Bulletin variant %d selected version %d with %d mobile transmissions",
                        variant, observedVersion, mobileBursts);
        }
        if (scenario == "dualLeg" && boardBursts != 20)
            throw cRuntimeError("Missing valid or deliberately CRC-corrupted bulletin RF from either leg");
        if (scenario == "priorityVersions" && (mobileBursts != 1 || sender->outcomes.size() != 1 ||
            sender->outcomes.at(request).first != VDE_SUCCESS))
            throw cRuntimeError("Highest-priority board did not authorize one mobile RF burst");
        if (scenario == "channels" && (boardBursts != 4 || mobileBursts != 1 ||
            sender->outcomes.size() != 1 || sender->outcomes.at(request).first != VDE_SUCCESS))
            throw cRuntimeError("Expected one complete board and one successful mobile request");
        const auto expected = scenario == "dualLeg" ? 5 : scenario == "priorityVersions" ? 4 : scenario == "channels" ? 2 : scenario == "authentication" ? 3 : scenario == "reception" ? 9 : scenario == "area" ? 2 : 1;
        if (checks != expected || !actions.empty())
            throw cRuntimeError("A VDE-TER fixture check did not run");
        EV << "VDE-TER bulletin observations passed\n";
    }

  public:
    virtual ~VdeTerBulletinProbe() { cancelAndDelete(action); }
};

Define_Module(VdeTerBulletinProbe);

} // namespace inet::vdes::test

#endif
