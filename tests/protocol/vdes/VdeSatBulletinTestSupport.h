// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESATBULLETINTESTSUPPORT_H
#define __INET_VDESATBULLETINTESTSUPPORT_H

#include <functional>
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"

#include <omnetpp/cfutureeventset.h>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/lifecycle/LifecycleController.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "ardora/linklayer/vdes/VdesTransmissionCoordinator.h"
#include "ardora/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "ardora/linklayer/vdes/sat/VdeSatMac.h"
#include "ardora/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerFrameCodec.h"
#include "ardora/linklayer/vdes/ter/VdeTerMac.h"
#include "ardora/linklayer/vdes/ter/VdeTerResourceMessage_m.h"
#include "ardora/linklayer/vdes/ter/VdeTerUnsignedSegment.h"
#include "ardora/linklayer/vdes/ter/VdeSocket.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarTransmissionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "ardora/physicallayer/wireless/vdes/VdesModeReq_m.h"
#include "ardora/physicallayer/wireless/vdes/VdesPhyMode.h"
#include "ardora/physicallayer/wireless/vdes/VdesTransmitter.h"

namespace inet::vdes::test {

using namespace sat;
using namespace ter;
using namespace physicallayer;
using namespace units::values;

inline void requireBulletin(bool condition, const char *description)
{
    if (!condition)
        throw cRuntimeError("%s", description);
}

// Read the actual RNG result independently of the MAC's slot mapping.
struct RacDrawObservation {
    int index = -1;
};

inline VdeSatBulletin makeBulletin(int version, int start, int lifetime, int satelliteId = 1)
{
    auto value = makeShared<VdeSatSbbStart>();
    value->setSatelliteId(satelliteId);
    value->setPrimaryNetworkId(2);
    value->setRoamingNetworkId(3);
    value->setVersion(version);
    value->setStartSeconds(start);
    value->setLifetimeMinutes(lifetime);
    value->setBackupFrequency(2226);
    value->setTotalBytes(197);
    auto board = VdeSatBulletin::makeDefault(value);
    for (size_t i = 0; i < board.signature.size(); i++)
        board.signature[i] = i + 1;
    return board;
}

inline Ptr<VdeSatMacControl> makeMacControl(int version, int accessClass, int network = 2)
{
    auto control = makeShared<VdeSatMacControl>();
    control->setSatelliteId(1);
    control->setPrimaryNetworkId(network);
    control->setRoamingNetworkId(3);
    control->setVersion(version);
    control->setAccessClass(accessClass);
    control->setSelectionInterval(13);
    control->setRacLimit(4);
    return control;
}

class VdeSatSocketProbe : public ApplicationBase, public VdeSocket::Callback
{
  private:
    VdeSocket socket;

  protected:
    virtual void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            if (!isName("terApp"))
                socket.setServiceProtocol(vdeSatProtocol);
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override { socket.processMessage(message); }
    virtual void handleStartOperation(LifecycleOperation *) override { socket.bind(); }
    virtual void handleStopOperation(LifecycleOperation *) override { socket.destroy(); }
    virtual void handleCrashOperation(LifecycleOperation *) override { socket.destroy(); }
    virtual void socketBound(VdeServiceResult result) override { requireBulletin(result == VDE_SUCCESS, "Socket binding failed"); }
    virtual void socketClosed() override {}
    virtual void sendCompleted(uint64_t id, VdeServiceResult result) override { results.emplace_back(id, result, simTime()); }
    virtual void shortDataReceived(const VdeTerShortData& data) override
    {
        terrestrialReceipts.push_back(simTime());
        requireBulletin(isName("terApp"), "Unexpected terrestrial delivery");
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < data.getPayloadArraySize(); i++)
            bytes.push_back(data.getPayload(i));
        delivered.emplace_back(data.getSourceId(), data.getDestinationId(), std::move(bytes));
    }
    virtual void satelliteShortDataReceived(const VdeSatShortDelivery& data) override
    {
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < data.getPayloadArraySize(); i++)
            bytes.push_back(data.getPayload(i));
        delivered.emplace_back(data.getSourceId(), data.getDestinationId(), std::move(bytes));
    }
    virtual void segmentReceived(const VdeTerSegmentData& data) override
    {
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < data.getPayloadArraySize(); i++)
            bytes.push_back(data.getPayload(i));
        segments.emplace_back(data.getSourceId(), data.getDestinationId(), std::move(bytes));
        segmentReceiptTime = simTime();
    }

  public:
    std::vector<std::tuple<uint64_t, VdeServiceResult, simtime_t>> results;
    std::vector<std::tuple<uint32_t, uint32_t, std::vector<uint8_t>>> delivered;
    std::vector<std::tuple<uint32_t, uint32_t, std::vector<uint8_t>>> segments;
    std::vector<simtime_t> terrestrialReceipts;
    simtime_t segmentReceiptTime = SIMTIME_ZERO;

    void submit(uint32_t destination, int bytes, bool acknowledge = false, uint8_t fill = 0x5a)
    {
        Enter_Method_Silent();
        socket.sendShortData(destination, std::vector<uint8_t>(bytes, fill),
            acknowledge ? VDE_SHORT_ACKNOWLEDGED : VDE_SHORT_UNACKNOWLEDGED);
    }

    void page(uint32_t ship)
    {
        Enter_Method_Silent();
        socket.page(ship);
    }

    void submitSegment(uint32_t destination, unsigned bytes, unsigned payloadOffset = 0)
    {
        Enter_Method_Silent();
        std::vector<uint8_t> payload(bytes);
        for (size_t i = 0; i < payload.size(); i++)
            payload[i] = (i + payloadOffset) % 251;
        socket.sendSegment(destination, payload);
    }

    void submitSegment(uint32_t destination, const std::vector<uint8_t>& payload, simtime_t expiry)
    {
        Enter_Method_Silent();
        socket.sendSegment(destination, payload, expiry);
    }
};

Define_Module(VdeSatSocketProbe);

// Only paging case 8 replaces post-decoding measurements. Control the
// previous and current subframes separately to distinguish stale samples
// from first-only, last-only and mean feedback.
class PagingQualityChannel : public cIdealChannel
{
  public:
    int observations = 0;

    virtual Result processMessage(cMessage *message, const SendOptions&, simtime_t) override
    {
        auto packet = check_and_cast<Packet *>(message);
        if (packet->isName("VDE-SAT MAC control") || packet->isName("VDE-SAT ASC")) {
            const auto time = packet->getTag<SignalTimeInd>()->getStartTime();
            const auto slot = VdesSlotClock().slotAt(time);
            requireBulletin(observations < 3 && slot == (observations == 0 ? 2340 : observations == 1 ? 3060 : 3075) &&
                packet->isName(observations == 2 ? "VDE-SAT ASC" : "VDE-SAT MAC control"), "Unexpected ASC quality stimulus");
            // Table 11, Link 32. The corresponding codes are 140, 40 and 80.
            const double db = observations == 0 ? 25 : observations == 1 ? 0 : 10;
            packet->addTagIfAbsent<SnirInd>()->setAverageSnir(std::pow(10., db / 10) * 4200 / 50000);
            ++observations;
        }
        return Result();
    }
};

Define_Channel(PagingQualityChannel);

class VdeSatBulletinProbe : public cSimpleModule, public cListener, public LifecycleController
{
  private:
    struct Transmission {
        simtime_t start;
        int type;
        Ptr<const VdeSatMessage> message;
    };
    VdeSatMac *vessel = nullptr;
    VdesTransmissionCoordinator *coordinator = nullptr;
    IRadioMedium *medium = nullptr;
    const IRadio *satelliteReceiver = nullptr;
    std::map<cMessage *, std::function<void()>> actions;
    std::vector<Transmission> downlinks;
    std::vector<Transmission> uplinks;
    std::vector<simtime_t> terrestrial;
    std::vector<int> guardSequences;
    size_t observedGuards = 0;
    size_t receivedGuards = 0;
    std::vector<simtime_t> sharedAcks;
    std::vector<simtime_t> shortReplyEnds;
    std::vector<simtime_t> sharedData;
    std::vector<simtime_t> receivedTer;
    simtime_t terArrival, terEnd, satArrival, satEnd;
    int terrestrialBulletins = 0;
    int shoreGrants = 0;
    int shoreFragments = 0;
    std::vector<std::pair<simtime_t, std::vector<uint8_t>>> sharedTerFragments;
    size_t sharedTerReceived = 0;
    size_t receivedSbbFragments = 0;
    size_t receivedAscSlots = 0;
    int defaultMessages = 0;

    bool lateShoreGrant() const { return variant == 55 || variant == 60; }

    bool hasOperationalShore() const
    {
        return variant < 21 || variant == 27 || variant == 30 || (variant >= 29 && variant % 2 == 1);
    }

    bool usesUpperBulletin() const { return variant == 29 || variant == 30; }

    bool expectsExclusiveDownlink() const
    {
        // 27–28 force pair A. Others protect occupied or guard slots.
        return variant == 27 || variant == 28 || variant == 29 || variant == 31 || variant == 32 ||
            variant == 34 || variant == 35 || variant == 39 || variant == 40 || variant == 49 || variant == 56 || variant == 57 || variant == 61;
    }

    int bulletinSlot(int fragment) const
    {
        constexpr int slots[] = {12, 90, 96, 102};
        const int offset = variant == 29 ? 180 : variant == 30 ? 90 : 0;
        return 2250 * (fragment / 4) + offset + slots[fragment % 4];
    }

    int satelliteBulletinParts = 0;

    std::vector<intval_t> acquisitions;
    std::map<int, std::multiset<std::pair<int, int>>> trainingPeaks;
    std::map<int, std::set<int>> trainingSources;
    std::map<std::vector<uint8_t>, int> trainingBlocks;
    simtime_t lastQueryEnd;
    std::map<int, std::set<int>> decodedTraining;
    std::vector<std::vector<uint8_t>> sharedFrames;
    struct DownlinkHistory {
        int session = 0;
        int replies = 0;
        int grants = 0;
        int channel = 0;
        std::vector<uint8_t> masks;
        std::vector<uint8_t> dropped;
    };
    DownlinkHistory histories[2];
    int pagingQueriesChecked = 0;
    PagingQualityChannel *pagingQuality = nullptr;
    int64_t measuredAsc = -1;
    int64_t queryAsc = -1;
    unsigned qualitySum = 0;
    unsigned qualitySamples = 0;
    int pagingResponsesChecked = 0;
    int simplifiedRepliesReceived = 0;
    VdeSatSocketProbe *shipApp = nullptr;
    VdeSatSocketProbe *satApp = nullptr;
    std::string scenario;
    int variant = 0;
    int intercepted = 0;
    int lostControls = 0;
    simtime_t finalAckDeadline;
    simtime_t finalBroadcastRfEnd;
    simtime_t broadcastExpiry;
    static constexpr uint32_t shipId = 244001001;
    static constexpr int ascStarts[] = {90, 810, 1530};
    static constexpr int racStarts[] = {630, 1350, 2070};
    static constexpr int freshBroadcastSize = 40;
    static constexpr unsigned freshBroadcastOffset = 73;

    void operateVessel(LifecycleOperation *operation)
    {
        std::map<std::string, std::string> parameters;
        operation->initialize(getParentModule()->getSubmodule("vessel"), parameters);
        initiateOperation(operation);
    }

    bool scriptedPaging() const { return scenario == "paging" && (variant == 3 || variant == 4); }

    // Table 74, Link 20. Literal CRC-16 values cover the ten bytes
    // before the CRC, including the version and simplified-terminal bit.
    std::vector<uint8_t> simplifiedReply() const
    {
        return {21, 14, 139, 40, uint8_t(variant == 4 ? 234 : 233), 0x21, 0, 35, 35, 35,
            uint8_t(variant == 4 ? 0xa9 : 0x21), 0x36};
    }

    void pageSimplifiedTerminal(const ITransmission& query)
    {
        suppressReception(query, "vessel");
        const VdesSlotClock clock;
        auto slot = clock.slotAt(query.getEndTime()) + 1;
        while (std::find(std::begin(racStarts), std::end(racStarts), slot % 2250) == std::end(racStarts))
            ++slot;
        at(clock.atSlot(slot), [this] {
            auto packet = new Packet("Simplified terminal", makeShared<BytesChunk>(simplifiedReply()));
            packet->addTag<PacketProtocolTag>()->setProtocol(&vdeSatProtocol);
            packet->addTag<VdesModeReq>()->setLinkId(20);
            const auto band = packet->addTag<SignalBandReq>();
            band->setCenterFrequency(Hz(157312500));
            band->setBandwidth(Hz(50000));
            packet->addTag<SignalPowerReq>()->setPower(W(5));
            send(packet, "uplink");
        });
    }

    void transmitShort(uint8_t sequence = 0)
    {
        auto data = makeShared<VdeSatShortUplink>();
        data->setSourceId(244001001);
        data->setDestinationId(1);
        data->setData(sequence);
        transmit(data, 20);
    }

    void at(simtime_t time, const std::function<void()>& action)
    {
        auto timer = new cMessage("Bulletin observation");
        actions.emplace(timer, action);
        scheduleAt(time, timer);
    }

    void transmit(const Ptr<const VdeSatMessage>& message, int mode, const char *path = nullptr)
    {
        auto packet = new Packet("Scripted satellite fixture burst", encodeVdeSatFrame(mode, message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeSatProtocol);
        packet->addTag<VdesModeReq>()->setLinkId(mode);
        const auto band = packet->addTag<SignalBandReq>();
        const auto uplink = mode == 20 || mode == 21;
        band->setCenterFrequency(Hz(uplink ? 157312500 : 161912500));
        band->setBandwidth(Hz(50000));
        packet->addTag<SignalPowerReq>()->setPower(W(12.5));
        send(packet, path ? path : uplink ? "uplink" : "downlink");
    }

    // A1-2.1, dBW per square metre in 4 kHz. The fixture models
    // isotropic radiation and assumes flat spectral density over Link 28.
    static double fluxLimit(double elevation)
    {
        if (elevation < 45)
            return -149 + 0.16 * elevation;
        if (elevation < 60)
            return -142 + 0.53 * (elevation - 45);
        return -134 + 0.1 * (elevation - 60);
    }

    const IRadio *terrestrialReceiver() const
    {
        auto ship = getParentModule()->getSubmodule("extra", 1);
        return check_and_cast<const IRadio *>(ship->getSubmodule("terRadio")->getSubmodule("receiver", 3));
    }

    // Each link profile repeats eight access seeds. Within a seed, policy
    // zero sends no application data and policy five uses exclusive pair A.
    static constexpr double uncoordinatedWatts[] = {12.5, 12.5, 6.25, 4.6875, 3.125, 12.5, 12.5, 12.5, 3.125};
    int uncoordinatedPolicy() const { return variant % std::size(uncoordinatedWatts); }
    int uncoordinatedProfile() const { return variant / (8 * std::size(uncoordinatedWatts)); }

    void checkDownlinkFlux(const ITransmission& tx) const
    {
        const auto monitor = scenario == "operational" || scenario == "liveGrant" || scenario == "uncoordinated" ? terrestrialReceiver() :
            check_and_cast<const IRadio *>(getParentModule()->getSubmodule("monitorRadio"));
        const double watts = scenario == "uncoordinated" ? uncoordinatedWatts[uncoordinatedPolicy()] :
            (scenario == "operational" && (variant == 17 || variant == 23 || variant == 62)) ? 6.25 : 12.5;
        const auto arrival = medium->getArrival(monitor, &tx);
        const auto path = tx.getStartPosition() - arrival->getStartPosition();
        const double range = path.length();
        // In this fixture x is the local vertical at the vessel.
        const double elevation = std::asin(path.x / range) * 180 / M_PI;
        const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx.getAnalogModel());
        const double flux = 10 * std::log10(band->getPower().get() * 4000 /
            (band->getBandwidth().get() * 4 * M_PI * range * range));
        requireBulletin(band->getPower() == W(watts) && band->getBandwidth() == Hz(100000),
            "Unexpected power or bandwidth for the shared Link 28 burst");
        const auto limit = fluxLimit(elevation);
        if (elevation < 89) {
            // A1-2.1 gives a limit per 4 kHz at a vertical dipole. Compare
            // actual scalar power with free space and the short dipole gain.
            // Table 10. Compare integrated power with independent midpoint
            // quadrature of the squared root-raised-cosine response.
            const auto reception = medium->getReception(monitor, &tx);
            const auto analog = check_and_cast<const ScalarReceptionAnalogModel *>(reception->getAnalogModel());
            const double wavelength = 299792458. / 161837500;
            const double dipole = 1.5 * (1 - std::pow(path.x / range, 2));
            double eirp = watts;
            if (par("pointingTrial").boolValue()) {
                // Three dwells at 0, 20 and 40 degrees off the vessel.
                // The terrestrial monitor is displaced 1010 m along y.
                const int dwell = tx.getStartTime() < SimTime(160) ? 0 : tx.getStartTime() < SimTime(220) ? 1 : 2;
                const double cosine = 1200000 / range * std::cos(dwell * M_PI / 9);
                const double exponent = -3 / (20 * std::log10(std::cos(M_PI / 12)));
                eirp *= 4 * std::pow((1 + cosine) / 2, exponent / 2);
                std::cout << "Pointing " << dwell << " " << eirp << "\n";
            }
            const double reference = eirp * dipole * std::pow(wavelength / (4 * M_PI * range), 2);
            const double power = analog->getPower().get();
            requireBulletin(std::abs(range - 1200000) < 1 && std::abs(power / reference - 1) < 1e-4,
                "Unexpected inclined-path power at the vertical dipole");
            double peak = 0, total = 0;
            for (int low = -50000; low <= 46000; low += 1000) {
                double expected = 0;
                for (int j = 0; j < 4000; j += 10) {
                    const auto f = std::abs(low + j + 5);
                    const auto amplitude = f <= 27000 ? 1.0 : f >= 45000 ? 0.0 :
                        std::cos(M_PI * (f - 27000) / 36000);
                    expected += amplitude * amplitude * 10 / 72000;
                }
                const auto measured = VdesTransmitter::link28BandPower(analog->getPower(), Hz(low), Hz(low + 4000)).get();
                requireBulletin(std::abs(measured / power - expected) < 1e-8, "Unexpected Link 28 spectral power");
                peak = std::max(peak, measured);
                if ((low + 50000) % 4000 == 0)
                    total += measured;
            }
            requireBulletin(std::abs(total / power - 1) < 1e-12 && std::abs(peak / power - 4.0 / 72) < 1e-12,
                "Link 28 power not conserved or wrong peak 4 kHz band");
            const double estimate = 10 * std::log10(peak * 4 * M_PI / (wavelength * wavelength));
            if (par("pointingTrial").boolValue()) {
                requireBulletin(std::abs(elevation - 80) < 0.001 && estimate <= -132,
                    "Pointed antenna exceeded the 80 degree mask");
                return;
            }
            // At 54.2 and 54.4 degrees the estimated central flux is
            // respectively 0.068 dB above and 0.080 dB below A1-2.1.
            struct MaskPoint { double angle, limit; bool within; };
            const MaskPoint points[] = {{30, -144.2, false}, {50, -139.35, false},
                {54.2, -137.124, false}, {54.4, -137.018, true}, {65, -133.5, true}, {80, -132, true}};
            const auto point = std::find_if(std::begin(points), std::end(points),
                [=](const auto& p) { return std::abs(elevation - p.angle) < 0.001; });
            requireBulletin(point != std::end(points) && std::abs(limit - point->limit) < 0.001 &&
                (estimate <= limit) == (point->within || watts == 6.25), "Incorrect inclined-path flux comparison");
            EV << "Link 28 estimated central flux " << estimate << " at " << point->angle << " degrees "
               << (estimate <= limit ? "within mask" : "above mask") << "\n";
            return;
        }
        if (!(elevation > 89 && elevation <= 90 && flux <= limit))
            throw cRuntimeError("Link 28 elevation %g, flux %g, limit %g, transmitter %g W",
                elevation, flux, limit, band->getPower().get());
        // Table 10 gives Link 28 a 72 kchip/s root-raised-cosine
        // transmit filter with roll-off 0.25. For white chips the central
        // 4 kHz lies within the flat part of the normalized power spectrum.
        // Interpolate the last two Table 58 gain samples in dB. The
        // pattern is illustrative and does not change the scalar radio.
        const double gain = -2.2 + (elevation - 80) * (-5.5 + 2.2) / 10;
        const double peak = flux + 10 * std::log10(band->getBandwidth().get() / 72000.);
        const double directional = peak + gain;
        requireBulletin(directional > -139.8 && directional < -139.3 && directional < limit &&
            peak + 8 > limit, "Table 58 pointing sensitivity lost the flux-mask crossing");
        EV_INFO << "Link 28 central 4 kHz with example antenna " << directional << " dBW/m2\n";
        EV_INFO << "Link 28 flux " << flux << " dBW/m2 per 4 kHz at " << elevation << " degrees\n";
    }

    W terrestrialPower() const
    {
        return W(getParentModule()->par("terrestrialPower").doubleValueInUnit("W"));
    }

    void transmitTer(const Ptr<const VdeTerMessage>& message, int frequency, const Ptr<const VdeTerMessage>& preceding = nullptr)
    {
        auto packet = new Packet("Scripted TER shared-band burst", preceding ?
            encodeVdeTerFrames(17, {preceding, message}) : encodeVdeTerFrame(17, message));
        packet->addTag<PacketProtocolTag>()->setProtocol(&vdeTerProtocol);
        const auto band = packet->addTag<SignalBandReq>();
        band->setCenterFrequency(Hz(frequency));
        band->setBandwidth(Hz(100000));
        packet->addTag<SignalPowerReq>()->setPower(terrestrialPower());
        send(packet, "terrestrialOut");
    }

    void expectSettings(int version, int accessClass, int interval = 13, int quota = 4) const
    {
        const auto board = vessel->getActiveBoard();
        requireBulletin((board ? board->value.start->getVersion() : 0) == version, "Incorrect active satellite bulletin version");
        const auto& control = vessel->getAccessSettings();
        requireBulletin(control.getAccessClass() == accessClass && control.getSelectionInterval() == interval &&
            control.getRacLimit() == quota, "Incorrect satellite MAC control scope or fallback");
    }

    void expectReceptionVersion() const
    {
        const auto now = simTime();
        const int expected = receivedSbbFragments < 6 || now >= SimTime(300) ? 0 :
            now >= SimTime(150) && now < SimTime(210) ? 2 : 1;
        const auto board = vessel->getActiveBoard();
        const int actual = board ? board->value.start->getVersion() : 0;
        if (actual != expected)
            throw cRuntimeError("Received satellite bulletin version %d at %s, expected %d", actual, now.str().c_str(), expected);
    }

    void expectResults(const VdeSatSocketProbe& app, const std::vector<VdeServiceResult>& expected) const
    {
        requireBulletin(app.results.size() == expected.size(), "Unexpected number of satellite application outcomes");
        for (size_t i = 0; i < expected.size(); i++)
            if (std::get<1>(app.results[i]) != expected[i])
                throw cRuntimeError("Satellite result %zu was %d, expected %d", i, std::get<1>(app.results[i]), expected[i]);
    }

    int count(const std::vector<Transmission>& records, int type) const
    {
        return std::count_if(records.begin(), records.end(), [type](const auto& tx) { return tx.type == type; });
    }

    void expectSegmentBytes(const std::tuple<uint32_t, uint32_t, std::vector<uint8_t>>& segment,
        uint32_t expectedSource, uint32_t expectedTarget, int size, unsigned payloadOffset = 0) const
    {
        const auto& [source, target, bytes] = segment;
        requireBulletin(source == expectedSource && target == expectedTarget && bytes.size() == static_cast<size_t>(size),
            "Segment endpoints or length differed");
        for (int i = 0; i < size; i++)
            requireBulletin(bytes[i] == (i + payloadOffset) % 251, "Segment payload differed");
    }

    void expectSegment(const VdeSatSocketProbe& recipient, uint32_t expectedSource, uint32_t expectedTarget, int size) const
    {
        requireBulletin(recipient.segments.size() == 1, "Segment was not delivered exactly once");
        expectSegmentBytes(recipient.segments.front(), expectedSource, expectedTarget, size);
    }

    void setupFinalAckTimeout()
    {
        const bool uplink = variant == 0;
        const auto sender = uplink ? shipApp : satApp;
        const auto recipient = uplink ? satApp : shipApp;
        const auto source = uplink ? shipId : 1u;
        const auto destination = uplink ? 0x10203040u : shipId;
        const int accessType = uplink ? 20 : 21;
        const int ackType = uplink ? 13 : 29;
        at(SimTime(64), [=] { sender->submitSegment(destination, 40); });
        at(SimTime(150), [=] {
            expectResults(*sender, {VDE_NO_ACK});
            expectSegment(*recipient, source, destination, 40);
            const auto& data = uplink ? uplinks : downlinks;
            requireBulletin(lostControls == 1 && count(downlinks, 12) == 1 && count(uplinks, accessType) == 1 &&
                count(data, 30) == 1 && count(uplink ? downlinks : uplinks, ackType) == 1,
                "The unconfirmed segment used RF outside its original grant");
            requireBulletin(std::get<2>(sender->results.front()) == finalAckDeadline,
                "The sender did not time out at its final ACK deadline");
            sender->submitSegment(destination, 40, 73);
        });
        at(SimTime(235), [=] {
            expectResults(*sender, {VDE_NO_ACK, VDE_SUCCESS});
            requireBulletin(std::get<0>(sender->results[0]) != std::get<0>(sender->results[1]) &&
                recipient->segments.size() == 2, "Fresh access did not complete as a separate transfer");
            expectSegmentBytes(recipient->segments[0], source, destination, 40);
            expectSegmentBytes(recipient->segments[1], source, destination, 40, 73);
            auto sessionIds = std::vector<int>{};
            for (const auto& tx : uplink ? uplinks : downlinks)
                if (const auto fragment = dynamicPtrCast<const VdeSatFragment>(tx.message)) {
                    requireBulletin(tx.type == 30, "The single-fragment fixture sent a continuation");
                    sessionIds.push_back(fragment->getSessionId());
                }
            requireBulletin(count(uplinks, accessType) == 2 && count(downlinks, 12) == 2 &&
                count(uplink ? downlinks : uplinks, ackType) == 2 && sessionIds.size() == 2 && sessionIds[0] != sessionIds[1],
                "Fresh access did not get a new grant and session ID");
            EV_INFO << "Satellite final ACK timeout and fresh access passed at deadline " << finalAckDeadline << "\n";
        });
    }

    static simtime_t slotStart(int64_t slot)
    {
        // Relative slot indices, two seconds per 75 slots, rounded once.
        return SimTime::fromRaw((slot * 2 * SimTime::getScale() + 37) / 75);
    }

    simtime_t verifyDownlinkBursts(const std::vector<int>& expected, bool allowEmptyGrant = false) const
    {
        // Seed 0, pair A, LC 3. One Link ID 25 burst per subframe.
        // 3004 bytes require six fragments at 578 bytes per burst.
        constexpr std::array<int, 9> asc{3060, 3780, 4590, 5310, 6030, 6840, 7560, 8280, 9090};
        const auto lead = SimTime(2, SIMTIME_MS);
        // Figure 52 and A5-3.8. LC 3 uses the second five-slot ACK opportunity.
        const auto ackStart = [&](int index) { return slotStart(asc.at(index) + 515); };
        int grants = 0, fragments = 0, acks = 0;
        int session = 0;
        for (const auto& tx : downlinks) {
            if (tx.type == 12) {
                const auto grant = staticPtrCast<const VdeSatAllocation>(tx.message);
                if (!grants)
                    session = grant->getSessions(0);
                requireBulletin(grants == fragments && session != 0 && grant->getSessions(0) == session &&
                    grant->getShips(0) == shipId && grant->getChannels(0) == 3 && grant->getLinkIds(0) == 25 &&
                    tx.start == slotStart(asc.at(grants)) - lead, "Wrong downlink grant or session");
                ++grants;
            }
            else if (const auto frag = dynamicPtrCast<const VdeSatFragment>(tx.message)) {
                requireBulletin(fragments < int(expected.size()), "Unexpected extra downlink fragment");
                const int index = expected[fragments];
                if (grants != fragments + 1 || frag->getSessionId() != session ||
                    tx.start != slotStart(asc.at(fragments) + 120) - lead ||
                    tx.type != (index == 0 ? 30 : index == 5 ? 32 : 31) || frag->getIndex() != (index ? index : 5))
                    throw cRuntimeError("Expected downlink fragment %d in burst %d", index, fragments + 1);
                ++fragments;
            }
        }
        requireBulletin(fragments == int(expected.size()), "Wrong number of downlink fragments before completion");
        for (const auto& tx : uplinks)
            if (tx.type == 29) {
                const auto ack = staticPtrCast<const VdeSatDownlinkAck>(tx.message);
                requireBulletin(ack->getShipId() == shipId && ack->getSatelliteId() == 1 &&
                    tx.start == ackStart(acks),
                    "Wrong ship, satellite or downlink ACK slot");
                ++acks;
            }
        requireBulletin(count(uplinks, 21) == 1 && acks == grants &&
            (grants == fragments || (allowEmptyGrant && grants == fragments + 1)),
            "Unexpected downlink access, grant or ACK count");
        return ackStart(acks - 1) + SimTime(263) / 2100;
    }

    // A5-3.11. Cases 1 and 2 lose the same two ACKs with N=2 and N=3.
    // Case 4 loses two pairs separated by a successful ACK.
    void verifyDownlinkLimit() const
    {
        constexpr std::array<int, 8> transmissions{6, 2, 6, 3, 6, 1, 6, 4};
        constexpr std::array<int, 8> losses{1, 2, 2, 3, 4, 1, 3, 4};
        const int expected = transmissions.at(variant);
        const bool stopped = expected < 6;
        requireBulletin(lostControls == losses.at(variant), "Wrong number of lost downlink ACKs");
        std::vector<int> sequence{0, 1, 2, 3, 4, 5};
        sequence.resize(expected);
        const auto ackEnd = verifyDownlinkBursts(sequence);
        expectResults(*satApp, {stopped ? VDE_NO_ACK : VDE_SUCCESS});
        // Link ID 20 airtime plus the maximum 3000 km propagation delay.
        const auto deadline = ackEnd + SimTime(3000000. / 299792458);
        const auto completion = std::get<2>(satApp->results.front());
        if (stopped)
            requireBulletin(completion == deadline && shipApp->segments.empty(),
                "Downlink did not stop at the Nth missed ACK deadline or delivered incomplete data");
        else {
            requireBulletin(completion > ackEnd && completion <= deadline, "Success outside final ACK arrival window");
            expectSegment(*shipApp, 1, shipId, 3000);
        }
    }

    int scriptedRenewals = 0;

    int rolloverRenewal() const
    {
        constexpr std::array<int, 10> subframes{7, 7, 6, 12, 13, 7, 8, 9, 10, 11};
        return subframes.at(variant);
    }

    void verifyRollover() const
    {
        const bool scripted = variant >= 2;
        requireBulletin(lostControls == (scripted ? 7 : variant) && scriptedRenewals == (scripted ? 1 : 0),
            "Wrong number of suppressed or substituted ACKs");
        requireBulletin(count(uplinks, 20) == 1 && count(downlinks, 12) == 1 &&
            count(downlinks, 13) == (scripted ? 7 : 2), "Unexpected uplink access, allocation or ACK count");
        const auto grantTx = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& tx) { return tx.type == 12; });
        const auto grant = staticPtrCast<const VdeSatAllocation>(grantTx->message);
        requireBulletin(grant->getShips(0) == shipId && grant->getSessions(0) != 0 && grant->getLinkIds(0) == 21 &&
            grant->getChannels(0) == 7 && grant->getChannels(1) == 255, "Unexpected rollover grant");

        // Figure 52, pair A. LC 7 starts 480 slots after the ASC and has
        // 30 one-slot opportunities per subframe. The first grant is in minute 2.
        constexpr std::array<int, 3> asc{90, 810, 1530};
        const auto controlStart = [](int64_t slot) { return slotStart(slot) - SimTime(2, SIMTIME_MS); };
        size_t first = 0;
        while (first < asc.size() && grantTx->start >= controlStart(2250 + asc[first] + 90))
            ++first;
        requireBulletin(first < asc.size() && grantTx->start >= controlStart(2250 + asc[first]),
            "Uplink allocation outside the expected ASC");
        const auto ascSlot = [&](int offset) {
            const auto frame = first + offset;
            return 2250 * (1 + frame / 3) + asc[frame % 3];
        };
        int response = 0;
        for (const auto& tx : downlinks)
            if (tx.type == 13) {
                ++response;
                const auto start = ascSlot(scripted || response == 1 ? response : 8);
                requireBulletin(tx.start >= controlStart(start) && tx.start < controlStart(start + 90),
                    "Uplink acknowledgment outside the expected ASC");
            }
        if (variant != 0) {
            // Last 15-slot reply opportunity, Link ID 32 airtime and arrival margin.
            const auto deadline = controlStart(ascSlot(1 + rolloverRenewal()) + 75) +
                SimTime(1645) / 4200 + SimTime(3000000. / 299792458);
            requireBulletin(std::get<2>(shipApp->results.front()) == deadline, "Wrong rollover ACK timeout");
        }
        // 30 originals were confirmed. Another 176 occupy positions 1–176.
        // Retry only where the grant extends beyond position 200.
        const int retries = std::clamp(30 * rolloverRenewal() - 200, 0, 176);
        std::array<Ptr<const VdeSatFragment>, 206> originals{};
        size_t sent = 0;
        for (const auto& tx : uplinks) {
            if (tx.type == 20) {
                requireBulletin(staticPtrCast<const VdeSatResourceRequest>(tx.message)->getSizeBin() == 12 &&
                    tx.start < grantTx->start, "Wrong size bin or request after grant");
                continue;
            }
            const auto frag = dynamicPtrCast<const VdeSatFragment>(tx.message);
            const auto ordinal = sent < 206 ? sent : 30 + sent - 206;
            const auto burst = sent < 206 ? sent : sent + 24;
            const auto slot = ascSlot(burst / 30) + 480 + burst % 30;
            const auto expected = slotStart(slot);
            // Message 30 carries the last index in the index field.
            if (!frag || sent >= originals.size() + retries || tx.start != expected || frag->getSessionId() != grant->getSessions(0) ||
                tx.type != (ordinal == 0 ? 30 : ordinal == 205 ? 32 : 31) || frag->getIndex() != (ordinal ? ordinal : 205))
                throw cRuntimeError("Unexpected uplink fragment at transmission %zu, expected index %zu at slot %zu",
                    sent + 1, ordinal, slot);
            if (sent < originals.size())
                originals[ordinal] = frag;
            else {
                const auto& original = originals.at(ordinal);
                requireBulletin(frag->getPayloadArraySize() == original->getPayloadArraySize(), "Retry length changed");
                for (size_t i = 0; i < original->getPayloadArraySize(); ++i)
                    requireBulletin(frag->getPayload(i) == original->getPayload(i), "Retry bytes changed");
            }
            ++sent;
        }
        if (sent != originals.size() + retries)
            throw cRuntimeError("Expected 206 original uplink fragments and %d retries, saw %zu transmissions", retries, sent);
    }

    void verifyRolloverAck(const Packet& packet, const VdeSatUplinkAck& ack) const
    {
        const int response = count(downlinks, 13);
        const bool first = response == 1;
        const auto bytes = packet.peekDataAsBytes()->getBytes();
        const auto grant = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& tx) { return tx.type == 12; });
        requireBulletin(grant != downlinks.end() && bytes.size() == 39 && bytes[1] == 1 &&
            bytes[2] == (shipId >> 24) && bytes[3] == ((shipId >> 16) & 255) &&
            bytes[4] == ((shipId >> 8) & 255) && bytes[5] == (shipId & 255) &&
            bytes[6] == staticPtrCast<const VdeSatAllocation>(grant->message)->getSessions(0),
            "Unexpected rollover acknowledgment");
        const int finalResponse = variant < 2 ? 2 : 7;
        const int renewal = response == finalResponse ? 0 : 8 - response;
        requireBulletin(bytes[7] == renewal && ack.getRenewal() == renewal, "Wrong satellite renewal");
        // Table 82 counts the oldest allocated position first. The first mask
        // starts with 170 pre-allocation bits. The final mask covers positions
        // 11–210 of the renewal, including the idle run at positions 177–200.
        for (int i = 0; i < 200; ++i) {
            const bool missing = bytes[10 + i / 8] & (0x80 >> (i % 8));
            // With scripted renewal the satellite sends a reply each subframe
            // until it receives all 206 originals. Only its last four slots are idle.
            const int position = 30 * response - 200 + i;
            const bool expected = variant >= 2 ? position < 0 || position >= 206 :
                first ? i < 170 : i >= 166 && i < 190;
            if (missing != expected)
                throw cRuntimeError("Wrong rollover ACK mask at bit %d", i);
        }
    }

    void setupAccess()
    {
        auto network = getParentModule();
        shipApp = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("vessel")->getSubmodule("satApp"));
        satApp = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("satellite")->getSubmodule("satApp"));
        if (scenario == "uplinkHistory")
            setupUplinkHistory();
        else if (scenario == "downlinkHistory") {
            at(SimTime(64), [this] {
                satApp->submitSegment(shipId, 3000);
                if (variant >= 8)
                    satApp->submitSegment(shipId + 1, 3000, 73);
            });
            at(SimTime(285), [this] {
                if (variant >= 8)
                    verifyConcurrentDownlinks();
                else
                    verifyDownlinkHistory();
                EV_INFO << "Downlink ACK history passed\n";
            });
        }
        else if (scenario == "downlinkLimit") {
            at(SimTime(64), [this] { satApp->submitSegment(shipId, 3000); });
            at(SimTime(235), [this] {
                verifyDownlinkLimit();
                EV_INFO << "Downlink ACK limit passed\n";
            });
        }
        else if (scenario == "finalAckTimeout")
            setupFinalAckTimeout();
        else if (scenario == "uplink") {
            at(SimTime(64), [this] {
                shipApp->submit(7, 1, true);
                shipApp->submit(7, 1, false, 0xa5);
                shipApp->submit(7, 2);
            });
            at(SimTime(118), [this] {
                expectResults(*shipApp, {VDE_FRAME_TOO_LONG, variant >= 1 && variant <= 3 ? VDE_NO_ACK : VDE_SUCCESS, VDE_SUCCESS});
                const auto& results = shipApp->results;
                requireBulletin(std::get<0>(results[0]) == 3 && std::get<0>(results[1]) == 1 && std::get<0>(results[2]) == 2,
                    "Unexpected short uplink request IDs");
                requireBulletin(count(uplinks, 33) == 1 && count(uplinks, 23) == 1 && satApp->delivered.size() == 2 &&
                    satApp->delivered[0] == std::make_tuple(shipId, 7u, std::vector<uint8_t>{0x5a}) &&
                    satApp->delivered[1] == std::make_tuple(shipId, 7u, std::vector<uint8_t>{0xa5}),
                    "Wrong short uplink endpoints, delivery order or bytes");
                // Last 15-slot ASC opportunity, Link ID 32 airtime and arrival margin.
                const auto deadline = slotStart(3135) - SimTime(2, SIMTIME_MS) + SimTime(1645) / 4200 + SimTime(3000000. / 299792458);
                const auto timedOut = variant == 1 || variant == 2;
                requireBulletin(shortReplyEnds.size() == (variant == 0 ? 1 : variant == 1 ? 2 : 3) &&
                    std::get<2>(results[1]) == (timedOut ? deadline : shortReplyEnds.back()) &&
                    (variant != 2 || shortReplyEnds.back() > deadline), "Short uplink finished outside its reply or timeout boundary");
                requireBulletin(uplinks.front().type == 33 && uplinks.back().type == 23 &&
                    uplinks.front().start < std::get<2>(results[1]) && uplinks.back().start >= std::get<2>(results[1]) &&
                    uplinks.back().start < std::get<2>(results[2]), "Second short uplink started during the wait");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "downlink" && variant == 5) {
            network->getSubmodule("vessel")->getSubmodule("satRadio")->getSubmodule("receiver")->subscribe("packetSentToUpper", this);
            for (int window = 0; window < 2; ++window)
                at(SimTime(window == 0 ? 72 : 92), [this, window] {
                    for (int i = 0; i < 6; ++i)
                        satApp->submit(shipId + (i % 2), 1, false, 10 + 6 * window + i);
                });
            at(SimTime(120), [this] {
                expectResults(*satApp, std::vector<VdeServiceResult>(12, VDE_SUCCESS));
                requireBulletin(count(downlinks, 16) == 12 && receivedAscSlots == 12 && uplinks.empty(),
                    "Missing ASC opportunities or unsolicited response to unacknowledged short data");
                requireBulletin(shipApp->delivered.size() == 6, "Address filtering did not isolate the six valid recipients");
                for (size_t i = 0; i < 6; ++i)
                    requireBulletin(shipApp->delivered[i] == std::make_tuple(1u, shipId, std::vector<uint8_t>{uint8_t(10 + 2 * i)}),
                        "Wrong payload or recipient in the ASC scan");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "downlink") {
            at(SimTime(64), [this] {
                satApp->submit(shipId, 23, true);
                satApp->submit(shipId, 23, false, 0xa5);
                satApp->submit(shipId, 24);
            });
            at(SimTime(120), [this] {
                expectResults(*satApp, {VDE_FRAME_TOO_LONG, variant >= 1 && variant <= 3 ? VDE_NO_ACK : VDE_SUCCESS, VDE_SUCCESS});
                // Request 3 is rejected immediately. Requests 1 and 2 go on air in order.
                const auto& results = satApp->results;
                requireBulletin(std::get<0>(results[0]) == 3 && std::get<0>(results[1]) == 1 && std::get<0>(results[2]) == 2,
                    "Unexpected short downlink request IDs");
                requireBulletin(count(downlinks, 14) == 1 && count(downlinks, 16) == 1,
                    "Expected one acknowledged and one unacknowledged short downlink");
                const auto first = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& tx) { return tx.type == 14; });
                const auto second = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& tx) { return tx.type == 16; });
                // The second response RAC ends with a five-slot opportunity at
                // slot 3770. Timeout includes Link ID 20 airtime and 3,000 km propagation.
                const auto deadline = slotStart(3770) + SimTime(263) / 2100 + SimTime(3000000. / 299792458);
                const auto timedOut = variant == 1 || variant == 2;
                requireBulletin(shortReplyEnds.size() == (variant == 0 ? 1 : variant == 1 ? 2 : 3) &&
                    std::get<2>(results[1]) == (timedOut ? deadline : shortReplyEnds.back()) &&
                    (variant != 2 || shortReplyEnds.back() > deadline), "Short downlink finished outside its reply or timeout boundary");
                requireBulletin(first->start < std::get<2>(results[1]) && second->start >= std::get<2>(results[1]) &&
                    second->start < std::get<2>(results[2]), "Second short downlink started before the first request completed");
                requireBulletin(shipApp->delivered.size() == 2 &&
                    shipApp->delivered[0] == std::make_tuple(1u, shipId, std::vector<uint8_t>(23, 0x5a)) &&
                    shipApp->delivered[1] == std::make_tuple(1u, shipId, std::vector<uint8_t>(23, 0xa5)),
                    "Wrong short downlink endpoints, delivery order or bytes");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "paging") {
            if (variant == 8) {
                auto source = network->getSubmodule("vessel")->getSubmodule("satRadio")->gate("receiveOut");
                auto destination = source->getNextGate();
                source->disconnect();
                pagingQuality = check_and_cast<PagingQualityChannel *>(cChannelType::get("PagingQuality")->create("measurements"));
                source->connectTo(destination, pagingQuality);
            }
            else if (variant >= 5)
                network->getSubmodule("vessel")->getSubmodule("satRadio")->getSubmodule("receiver")->subscribe("packetSentToUpper", this);
            if (scriptedPaging())
                network->getSubmodule("satellite")->getSubmodule("satRadio")->getSubmodule("receiver")->subscribe("packetSentToUpper", this);
            at(SimTime(variant == 8 ? 80 : 64), [this] { satApp->page(shipId); });
            if (variant == 2)
                at(SimTime(160), [this] { satApp->submit(shipId, 1, true); });
            at(SimTime(198), [this] {
                if (variant == 2)
                    expectResults(*satApp, {VDE_NO_ACK, VDE_SUCCESS});
                else
                    expectResults(*satApp, {variant == 4 ? VDE_NO_ACK : VDE_SUCCESS});
                const int queries = variant == 0 || variant == 3 || variant >= 5 ? 1 : 2;
                const int replies = variant == 2 ? 0 : queries;
                if (scriptedPaging())
                    requireBulletin(simplifiedRepliesReceived == replies, "Missing simplified reply at satellite receiver");
                requireBulletin(pagingQueriesChecked == queries && pagingResponsesChecked == replies &&
                    count(downlinks, 11) == queries && count(uplinks, 21) == replies &&
                    count(uplinks, 36) == (variant == 2 ? 1 : 0), "Paging RF or retry count differed");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "quota") {
            at(SimTime(64), [this] {
                for (int i = 0; i < (variant == 0 ? 4 : 3); i++)
                    shipApp->submit(7, 1);
            });
            if (variant != 0)
                at(SimTime(123), [this] { shipApp->submit(7, 1); });
            at(SimTime(965), [this] {
                requireBulletin(count(uplinks, 23) == 3, "A fourth RAC transmission escaped the rolling quota");
            });
            at(SimTime(1020), [this] {
                requireBulletin(count(uplinks, 23) == 4 && uplinks.back().start >= uplinks.front().start + SimTime(900),
                    "RAC quota did not survive until the oldest burst aged out");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "version") {
            at(SimTime(123198, SIMTIME_MS), [this] {
                auto control = makeMacControl(variant == 2 ? 2 : 1, variant >= 2 ? 0 : 255, variant ? 1 : 4);
                if (variant >= 3) {
                    control->setSelectionInterval(0);
                    control->setRacLimit(variant - 2);
                    control->setAdditionalRacModes(1); // Link 21 is optional in addition to 20.
                }
                else if (variant)
                    control->setSatelliteId(2);
                control->setRoamingNetworkId(0);
                transmit(control, 32);
            });
            const auto checkPrimary = [this] {
                expectSettings(1, 0, variant >= 3 ? 0 : 12, variant >= 3 ? variant - 2 : 3);
                requireBulletin(vessel->getAccessSettings().getAdditionalRacModes() == (variant >= 3 ? 1 : 0),
                    "Alternate RAC mode leaked between boards");
            };
            at(SimTime(149), checkPrimary);
            at(SimTime(151), [this] {
                expectSettings(2, 255, 0, 1);
                requireBulletin(vessel->getAccessSettings().getAdditionalRacModes() == 0, "RAC options leaked to board 2");
            });
            at(SimTime(211), checkPrimary);
            // The short-data service in this profile uses Link ID 20 even
            // when the board also permits 21. Check its payload limit.
            at(SimTime(124), [this] {
                shipApp->submit(7, 2);
                shipApp->submit(7, 1);
            });
            at(SimTime(157), [this] { shipApp->submit(7, 1); });
            at(SimTime(212), [this] { shipApp->submit(7, 1); });
            at(SimTime(255), [this] {
                // The first transmission still counts against the older
                // board's rolling quota when that board becomes active again.
                const bool exhausted = variant == 3;
                expectResults(*shipApp, {VDE_FRAME_TOO_LONG, VDE_SUCCESS, VDE_NO_ACCESS, exhausted ? VDE_NO_ACCESS : VDE_SUCCESS});
                requireBulletin(satApp->delivered.size() == (exhausted ? 1 : 2) &&
                    std::all_of(satApp->delivered.begin(), satApp->delivered.end(), [](const auto& delivery) {
                        return delivery == std::make_tuple(shipId, 7u, std::vector<uint8_t>{0x5a});
                    }), "RAC short-data payload did not reach the satellite");
                requireBulletin(count(uplinks, 23) == (exhausted ? 1 : 2) && uplinks.front().start < SimTime(150) &&
                    (exhausted || uplinks.back().start >= SimTime(210)),
                    "RAC did not follow future board activation and fallback");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "racDraw") {
            at(SimTime(64), [this] { shipApp->submit(7, 1); });
            at(SimTime(98), [this] {
                expectResults(*shipApp, {VDE_SUCCESS});
                // Pair A. Only 35 full five-slot bursts fit before the
                // guard. Two more are required by the selection interval.
                const auto draw = dynamic_cast<const RacDrawObservation *>(vessel->getRNG(0));
                const bool custom = variant >= 101 && variant < 138;
                requireBulletin(draw && draw->index >= 0 && draw->index < 37 &&
                    (custom ? variant - 101 == draw->index : variant >= 37 || variant == draw->index),
                    "Missing or incorrect RAC selection draw");
                // Two internal changes of direction consume slots from the
                // following RAC. Its final guard remains at offset 719.
                if (custom) {
                    const auto& map = vessel->getSlotMap();
                    for (int first : {2340, 3060}) {
                        for (int offset : {120, 211, 719})
                            requireBulletin(map.at(first + offset).function == VdeSatSlotFunction::GUARD,
                                "Received custom board lost a direction guard");
                        requireBulletin(map.at(first + 542).function == VdeSatSlotFunction::RAC &&
                            map.at(first + 542).length == 177, "Custom board did not debit the following RAC");
                    }
                }
                const int slot = (draw->index < 35 ? 2880 + 5 * draw->index : 3600 + 5 * (draw->index - 35)) + (custom ? 2 : 0);
                requireBulletin(count(uplinks, 23) == 1 && uplinks.front().start == slotStart(slot) &&
                    satApp->delivered.size() == 1 &&
                    satApp->delivered.front() == std::make_tuple(shipId, 7u, std::vector<uint8_t>{0x5a}),
                    "RAC draw selected an unexpected RF opportunity or delivered the wrong payload");
                if (!custom && variant >= 37) {
                    // Recover the index from the measured departure rather
                    // than counting the intercepted random generator value.
                    const auto actualSlot = VdesSlotClock().slotAt(uplinks.front().start);
                    const auto actualIndex = actualSlot < 3600 ? (actualSlot - 2880) / 5 : 35 + (actualSlot - 3600) / 5;
                    EV_INFO << "Ordinary satellite RAC index " << actualIndex << "\n";
                }
                EV_INFO << "RAC selection passed\n";
            });
        }
        else if (scenario == "rac" || scenario == "priority") {
            using Service = IVdesOwnTransmissionState::Service;
            const auto limited = scenario == "rac";
            const VdesSlotClock clock;
            at(SimTime(64), [this] {
                requireBulletin(vessel->getSlotMap().racStarts(630, -1).empty(), "Negative interval count produced RAC starts");
                const auto starts = vessel->getSlotMap().racStarts(630, 12);
                requireBulletin(starts.size() == 37 && starts[34] == 800 && starts[35] == 1350 && starts[36] == 1355 &&
                    vessel->getSlotMap().racStarts(631, 1) == std::vector<int64_t>({635, 640, 645, 650}),
                    "RAC selection did not enumerate whole bursts across guarded blocks");
                shipApp->submit(7, 1);
            });
            const std::array<Service, 4> blockers{Service::AIS, Service::ASM, Service::TER, Service::AIS};
            for (int i = 0; i < (limited ? 4 : 3); i++) {
                at(clock.atSlot(2880 + 5 * i), [this, service = blockers[i]] {
                    requireBulletin(coordinator->admit(service, simTime(), simTime() + SimTime(1, SIMTIME_MS)),
                        "Could not establish the higher-priority equipment commitment");
                });
            }
            if (limited)
                at(SimTime(77.3), [this] { shipApp->submit(7, 1); });
            at(SimTime(78), [this, limited, clock] {
                expectResults(*shipApp, limited ? std::vector<VdeServiceResult>{VDE_NO_ACCESS, VDE_SUCCESS} :
                    std::vector<VdeServiceResult>{VDE_SUCCESS});
                requireBulletin(count(uplinks, 23) == 1 && uplinks.front().start == clock.atSlot(limited ? 2900 : 2895),
                    "RAC transmitted despite a higher-priority commitment or counted a denied initiation toward quota");
                EV_INFO << "Satellite access passed\n";
            });
        }
        else if (scenario == "observationUplink" || scenario == "observationDownlink" ||
            scenario == "observationUplinkExpiry" || scenario == "observationDownlinkExpiry")
        {
            const auto expires = scenario == "observationUplinkExpiry" || scenario == "observationDownlinkExpiry";
            const auto up = scenario == "observationUplink" || scenario == "observationUplinkExpiry";
            auto sender = up ? shipApp : satApp;
            auto recipient = up ? satApp : shipApp;
            const auto source = up ? shipId : 1u;
            const auto destination = up ? 0x10203040u : shipId;
            // Observation v1. Origin 42, sequence 7, generation 63 s and 11 B salinity payload.
            const std::vector<uint8_t> observation {
                0x01, 0x00, 0x00, 0x00, 0x2a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07,
                0x00, 0x00, 0x00, 0x0e, 0xab, 0x17, 0xb6, 0x00, 0x00, 0x0b,
                's', 'a', 'l', 'i', 'n', 'i', 't', 'y', '=', '3', '5'
            };
            const auto expiry = expires ? SimTime(93) : SIMTIME_ZERO;
            at(SimTime(64), [=] { sender->submitSegment(destination, observation, expiry); });
            at(SimTime(235), [=] {
                if (expires) {
                    expectResults(*sender, {VDE_EXPIRED});
                    requireBulletin(std::get<2>(sender->results.front()) == expiry,
                        "Satellite service did not expire at the observation deadline");
                }
                else
                    expectResults(*sender, {VDE_SUCCESS});
                if (expires && up)
                    requireBulletin(recipient->segments.empty(), "Expired uplink reached the satellite socket");
                else {
                    requireBulletin(recipient->segments.size() == 1 &&
                        recipient->segments.front() == std::make_tuple(source, destination, observation) &&
                        recipient->segmentReceiptTime >= SimTime(64) &&
                        recipient->segmentReceiptTime < std::get<2>(sender->results.front()),
                        "Allocated satellite service did not preserve the complete observation");
                    requireBulletin(count(downlinks, 12) >= 1 && count(up ? uplinks : downlinks, 30) >= 1,
                        "Allocated satellite observation did not use an on-air assignment and data fragment");
                }
                EV_INFO << "Satellite observation segment " << (up ? "uplink" : "downlink")
                        << (expires ? " expired at " : " completed at ") << std::get<2>(sender->results.front())
                        << ", deliveries " << recipient->segments.size()
                        << ", receipt time " << recipient->segmentReceiptTime << "\n";
            });
        }
        else if (scenario == "reassign") {
            at(SimTime(64), [this] { shipApp->submitSegment(0x10203040u, 3000); });
            at(SimTime(199), [this] {
                expectResults(*shipApp, {variant == 2 ? VDE_SUCCESS : VDE_NO_ALLOCATION});
                requireBulletin(count(uplinks, 20) == 1 && count(downlinks, 12) == 1 && scriptedRenewals == 1,
                    "Expected one access, initial grant and replacement");
                const auto initial = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
                const auto grant = staticPtrCast<const VdeSatAllocation>(initial->message);
                requireBulletin(initial->start == slotStart(3060) - SimTime(2, SIMTIME_MS) &&
                    grant->getShips(0) == shipId && grant->getChannels(0) == 7 && grant->getLinkIds(0) == 21,
                    "Wrong initial allocation");
                int ordinal = 0;
                for (const auto& tx : uplinks)
                    if (const auto fragment = dynamicPtrCast<const VdeSatFragment>(tx.message)) {
                        const int first = ordinal < 30 ? 3540 : 4260;
                        requireBulletin(tx.start == slotStart(first + ordinal % 30) &&
                            fragment->getSessionId() == grant->getSessions(0) &&
                            fragment->getIndex() == (ordinal ? ordinal : 41), "Unexpected burst after reallocation");
                        ++ordinal;
                    }
                requireBulletin(ordinal == (variant == 2 ? 42 : 30), "Incorrect number of allocated bursts");
                if (variant == 2)
                    expectSegment(*satApp, shipId, 0x10203040u, 3000);
                else
                    requireBulletin(satApp->segments.empty(), "Interrupted segment delivered");
                EV_INFO << "Satellite reallocation passed\n";
            });
        }
        else if (scenario == "rollover") {
            at(SimTime(64), [this] { shipApp->submitSegment(0x10203040u, 15000); });
            at(SimTime(variant < 2 ? 325 : 445), [this] {
                expectResults(*shipApp, {variant == 0 ? VDE_SUCCESS : VDE_NO_ACK});
                expectSegment(*satApp, shipId, 0x10203040u, 15000);
                verifyRollover();
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "mixedDirections") {
            // Let the second vessel answer paging before the first requests
            // an uplink. Both transfers then need data in the same subframe.
            auto peer = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("satApp"));
            at(SimTime(64), [this] { satApp->submitSegment(shipId + 1, 1900); });
            at(SimTime(90), [this] { shipApp->submitSegment(0x10203040u, 170); });
            at(SimTime(235), [this, peer] {
                expectSegment(*peer, 1, shipId + 1, 1900);
                expectSegment(*satApp, shipId, 0x10203040u, 170);
                const auto starts = [](const std::vector<Transmission>& frames) {
                    std::vector<simtime_t> times;
                    for (const auto& frame : frames)
                        if (frame.type >= 30 && frame.type <= 32)
                            times.push_back(frame.start);
                    return times;
                };
                const auto lead = SimTime(2, SIMTIME_MS);
                // In the subframe starting at 3780, the custom guards
                // shift LC 3 by one slot and LC 7 by two (A5-3.6).
                const int shift = variant == 7 ? 1 : 0;
                const auto up = 4260 + 2 * shift;
                requireBulletin(starts(downlinks) == std::vector<simtime_t>{
                    slotStart(3180 + shift) - lead, slotStart(3900 + shift) - lead,
                    slotStart(4710 + shift) - lead, slotStart(5430 + shift) - lead} &&
                    starts(uplinks) == std::vector<simtime_t>{slotStart(up), slotStart(up + 1), slotStart(up + 2)},
                    "Unexpected downlink or uplink position in dual-use data channels");
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "segmentUplink" || scenario == "segmentDownlink" || scenario == "segmentBroadcast" ||
            scenario == "allocation" || scenario == "retry") {
            const auto broadcast = scenario == "segmentBroadcast";
            const auto allocation = scenario == "allocation";
            const auto retry = scenario == "retry";
            const auto finalAckLoss = scenario == "segmentDownlink" && variant >= 4;
            const auto up = scenario != "segmentDownlink" && !broadcast && !(retry && variant == 1);
            const int size = finalAckLoss ? 400 : !retry && variant == 1 ? 3000 : up ? 170 : 1900;
            auto sender = up ? shipApp : satApp;
            auto recipient = up ? satApp : shipApp;
            auto secondReceiver = broadcast ? check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("satApp")) : nullptr;
            const auto destination = up ? 0x10203040u : broadcast ? 0u : shipId;
            at(SimTime(64), [=] { sender->submitSegment(destination, size); });
            if (allocation)
                at(SimTime(150), [=] { sender->submitSegment(destination, size); });
            at(SimTime(235), [=] {
                expectResults(*sender, allocation ? std::vector<VdeServiceResult>{VDE_NO_ALLOCATION, VDE_SUCCESS} :
                    std::vector<VdeServiceResult>{retry ? VDE_NO_ACK : VDE_SUCCESS});
                if (broadcast && variant >= 2) {
                    requireBulletin(recipient->segments.size() == 1 && secondReceiver->segments.size() == 2 && count(uplinks, 29) == 0,
                        "Reused broadcast session did not deliver exactly once to both ships without acknowledgments");
                    expectSegmentBytes(recipient->segments.front(), 1, 0, freshBroadcastSize, freshBroadcastOffset);
                    expectSegmentBytes(secondReceiver->segments.back(), 1, 0, freshBroadcastSize, freshBroadcastOffset);
                    EV_INFO << "Satellite broadcast ASC expiry " << broadcastExpiry << " and Session ID reuse passed\n";
                    EV_INFO << "Satellite segment passed\n";
                    return;
                }
                if (broadcast)
                    expectSegment(*secondReceiver, 1, 0, size);
                if (retry) {
                    requireBulletin(recipient->segments.empty(), "Satellite receiver delivered an incomplete segment");
                    const auto& dataTransmissions = up ? uplinks : downlinks;
                    requireBulletin(lostControls == 1 && count(dataTransmissions, 30) == 1,
                        "Satellite sender did not transmit exactly one first fragment under the zero-retry policy");
                    // The start carries the last index. Require exactly one original
                    // sequence, including all continuations and the end fragment.
                    int last = -1;
                    int ordinal = 0;
                    int session = -1;
                    size_t bytes = 0;
                    for (const auto& tx : dataTransmissions) {
                        if (tx.type < 30 || tx.type > 32)
                            continue;
                        const auto fragment = dynamicPtrCast<const VdeSatFragment>(tx.message);
                        requireBulletin(fragment != nullptr, "Undecodable satellite fragment");
                        if (!ordinal) {
                            last = fragment->getIndex();
                            session = fragment->getSessionId();
                        }
                        if (ordinal > last || fragment->getSessionId() != session ||
                            tx.type != (ordinal == 0 ? 30 : ordinal == last ? 32 : 31) ||
                            (ordinal && fragment->getIndex() != ordinal))
                            throw cRuntimeError("Unexpected zero-retry fragment %d, type %d, index %d, last %d",
                                ordinal, int(tx.type), int(fragment->getIndex()), last);
                        // The segment starts with a four-byte network-order length.
                        for (size_t i = 0; i < fragment->getPayloadArraySize(); ++i, ++bytes) {
                            const auto expected = bytes < 4 ? (size >> (8 * (3 - bytes))) & 255 : (bytes - 4) % 251;
                            requireBulletin(fragment->getPayload(i) == expected, "Wrong zero-retry fragment payload");
                        }
                        ++ordinal;
                    }
                    // The uplink grant fits all three fragments. Downlink LC 3
                    // grants one 578-byte burst before the lost start is reported.
                    requireBulletin(up ? last == 2 && ordinal == 3 && bytes == 174 :
                        last == 3 && ordinal == 1 && bytes == 578,
                        "Wrong fragment count or unexpected continuation after zero-retry loss");
                    EV_INFO << "Satellite segment passed\n";
                    return;
                }
                if (!finalAckLoss || variant == 4)
                    expectSegment(*recipient, up ? shipId : 1, destination, size);
                if (broadcast)
                    requireBulletin(std::get<2>(sender->results.front()) == finalBroadcastRfEnd,
                        "Broadcast completion did not coincide with the final RF end");
                if (finalAckLoss) {
                    requireBulletin(lostControls == 1 && count(downlinks, 12) == 2 &&
                        count(downlinks, 30) == 1 && count(uplinks, 29) == (variant == 4 ? 2 : 3),
                        "A lost final ACK did not cause exactly one renewal without retransmitting the payload");
                    const auto firstAck = std::find_if(uplinks.begin(), uplinks.end(), [](const auto& tx) { return tx.type == 29; });
                    const auto repeatedAck = std::find_if(std::next(firstAck), uplinks.end(), [](const auto& tx) { return tx.type == 29; });
                    requireBulletin((staticPtrCast<const VdeSatDownlinkAck>(firstAck->message)->getLoss(2) & 1) == 0 &&
                        (staticPtrCast<const VdeSatDownlinkAck>(repeatedAck->message)->getLoss(1) & 1) == 0 &&
                        std::get<2>(sender->results.front()) > repeatedAck->start,
                        "The renewal ACK did not confirm the retained fragment at the sender");
                    if (variant == 5) {
                        requireBulletin((staticPtrCast<const VdeSatDownlinkAck>(repeatedAck->message)->getLoss(2) & 1) == 0,
                            "The receiver did not ACK the duplicate on the continuing grant");
                        std::vector<uint8_t> original(size);
                        for (int i = 0; i < size; i++)
                            original[i] = i % 251;
                        auto fresh = original;
                        fresh[0] = 0x5a;
                        requireBulletin(recipient->segments.size() == 2 &&
                            recipient->segments[0] == std::make_tuple(1u, destination, original) &&
                            recipient->segments[1] == std::make_tuple(1u, destination, fresh),
                            "The retained ID did not admit exactly one fresh delivery after expiry");
                    }
                    EV_INFO << "Satellite segment passed\n";
                    return;
                }
                requireBulletin(count(uplinks, 20) == (allocation ? 5 : up ? 1 : 0) &&
                    count(downlinks, 12) >= 1 && count(up ? uplinks : downlinks, 30) == (variant >= 2 ? 2 : 1) &&
                    count(up ? uplinks : downlinks, 32) >= 1 &&
                    count(uplinks, 29) == (up || broadcast ? 0 : count(downlinks, 12) - (variant == 2 ? 1 : 0)),
                    "Satellite allocated service used the wrong signaling or fragment RF");
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "transition" || scenario == "visibility") {
            const auto transition = scenario == "transition";
            at(SimTime(64), [this, transition] { shipApp->submitSegment(7, transition ? 15000 : 3000); });
            at(SimTime(184), [this] { shipApp->submitSegment(7, 300); });
            at(SimTime(265), [this, transition] {
                expectResults(*shipApp, {transition ? VDE_INTERRUPTED : VDE_NO_ACK, VDE_SUCCESS});
                requireBulletin(satApp->segments.size() == 1 && std::get<2>(satApp->segments.front()).size() == 300 &&
                    count(uplinks, 20) == 2, "Satellite segment did not reacquire its association after interruption");
                if (transition)
                    for (const auto& tx : uplinks)
                        requireBulletin(tx.type < 30 || tx.start < SimTime(125) || tx.start >= SimTime(184), "An old grant survived bulletin activation");
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "allocationClass") {
            at(SimTime(64), [this] {
                shipApp->submit(7, 1);
                shipApp->submitSegment(7, 170);
            });
            at(SimTime(135), [this] {
                expectResults(*shipApp, {VDE_NO_ACCESS, VDE_SUCCESS});
                requireBulletin(count(uplinks, 20) == (variant == 1) && count(uplinks, 23) == (variant == 2),
                    "Access class did not distinguish resource requests from short data");
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "ascContention") {
            const VdesSlotClock clock;
            std::vector<VdeSatSocketProbe *> peers;
            for (int i = 0; i < 6; i++) {
                const auto peer = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", i)->getSubmodule("satApp"));
                peers.push_back(peer);
                at(clock.atSlot(2880 + 5 * i) - SimTime(1, SIMTIME_MS), [peer] { peer->submitSegment(7, 10); });
            }
            at(clock.atSlot(2910) - SimTime(1, SIMTIME_MS), [this] { shipApp->submit(7, 1, true); });
            at(SimTime(84.2), [this] {
                std::vector<Transmission> window;
                std::copy_if(downlinks.begin(), downlinks.end(), std::back_inserter(window), [](const auto& tx) {
                    return SimTime(81598, SIMTIME_MS) <= tx.start && tx.start < SimTime(84);
                });
                requireBulletin(window.size() == 6 && window.front().type == 34, "Due short acknowledgment did not precede the new allocations");
                for (int i = 1; i < 6; i++) {
                    const auto grant = dynamicPtrCast<const VdeSatAllocation>(window[i].message);
                    requireBulletin(grant && grant->getChannels(0) == 8 - i && grant->getChannels(1) == 255,
                        "ASC contention produced an overlapping or compound allocation");
                }
            });
            at(SimTime(155), [this, peers] {
                requireBulletin(count(uplinks, 20) == 7 && satApp->segments.size() == 6, "The sixth vessel did not retry after its grant expired");
                for (const auto app : peers)
                    expectResults(*app, {VDE_SUCCESS});
                EV_INFO << "Satellite segment passed\n";
            });
        }
        else if (scenario == "uncoordinated") {
            auto sender = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("terApp"));
            auto peer = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 1)->getSubmodule("terApp"));
            // The operator sees only the footprint. Traffic uses an independent RNG.
            const auto sat = network->getSubmodule("satellite")->getSubmodule("satMac");
            requireBulletin(sat->par("coordinatedShoreMac").stdstringValue().empty() &&
                !sat->par("terrestrialReservations").xmlValue()->getFirstChild() && !network->getSubmodule("shore", 0),
                "Unexpected coordination in the default-map experiment");
            for (int period = 0; period < 3; ++period) {
                if (uncoordinatedPolicy() != 0)
                    at(SimTime(100 + 60 * period), [=] { satApp->submitSegment(shipId, 900, period); });
                for (int j = 0; j < 8; ++j)
                    at(SimTime(120 + 60 * period + 2 * j), [=] { sender->submit(244001003, 17, false, 1 + 8 * period + j); });
                at(SimTime(159 + 60 * period), [=] {
                    if (uncoordinatedPolicy() != 0) {
                        requireBulletin(shipApp->segments.size() == size_t(period + 1), "Incomplete satellite transfer");
                        expectSegmentBytes(shipApp->segments.back(), 1, shipId, 900, period);
                        // This socket sends one segment per period, starting with request 1.
                        requireBulletin(satApp->results.size() == size_t(period + 1), "Missing or duplicate satellite completion");
                        const auto& [id, result, completed] = satApp->results.back();
                        requireBulletin(id == uint64_t(period + 1) && result == VDE_SUCCESS && completed > shipApp->segmentReceiptTime,
                            "Satellite completion did not confirm the delivered segment");
                        std::cout << "V55 " << variant << " segment " << period << " " << shipApp->segmentReceiptTime << "\n";
                    }
                });
            }
            at(SimTime(299), [=] {
                expectResults(*sender, std::vector<VdeServiceResult>(24, VDE_SUCCESS));
                for (size_t i = 0; i < peer->delivered.size(); ++i) {
                    const auto& [source, target, bytes] = peer->delivered[i];
                    requireBulletin(source == 244001002 && target == 244001003 && bytes.size() == 17 &&
                        bytes == std::vector<uint8_t>(17, bytes.front()), "Incorrect terrestrial payload");
                    std::cout << "V55 " << variant << " rx " << int(bytes.front()) << " " << peer->terrestrialReceipts.at(i) << "\n";
                }
                const size_t expected = uncoordinatedPolicy() == 0 ? 0 : 3;
                requireBulletin(shipApp->segments.size() == expected && satApp->results.size() == expected,
                    "Unexpected final satellite delivery or completion count");
            });
        }
        else if (scenario == "lowerGrant") {
            network->getSubmodule("shore", 0)->getSubmodule("terRadio")->subscribe("packetSentToUpper", this);
            auto shore = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("shore", 0)->getSubmodule("terApp"));
            auto origin = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("terApp"));
            if (variant != 4)
                at(SimTime(104), [origin] { origin->submitSegment(244000001, 1500); });
            if (variant != 2)
                at(SimTime(100), [this] { shipApp->submitSegment(10, 500); });
            at(SimTime(215), [=] {
                if (variant == 4)
                    requireBulletin(shoreGrants == 0 && shoreFragments == 0 && shore->segments.empty(),
                        "Terrestrial transfer in satellite-only control");
                else {
                    requireBulletin(shoreGrants == 1 && shoreFragments == 7 && sharedTerReceived == 7,
                        "Missing lower-band assignment, departures or matching receptions");
                    expectResults(*origin, {VDE_SUCCESS});
                    expectSegment(*shore, 244001002, 244000001, 1500);
                }
                if (variant == 2)
                    requireBulletin(sharedData.empty() && satApp->segments.empty(), "Satellite data in lower-band control");
                else {
                    requireBulletin(sharedData.size() == 7 && sharedData.front() == slotStart(variant == 3 ? 4264 : 4262),
                        "Shared uplink did not follow the live lower-band assignment");
                    expectResults(*shipApp, {VDE_SUCCESS});
                    expectSegment(*satApp, shipId, 10, 500);
                }
                EV_INFO << "Lower grant sharing passed\n";
            });
        }
        else if (scenario == "liveGrant") {
            network->getSubmodule("extra", 1)->getSubmodule("terRadio")->subscribe("packetSentToUpper", this);
            auto shore = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("shore", 0)->getSubmodule("terApp"));
            auto peer = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 1)->getSubmodule("terApp"));
            at(SimTime(lateShoreGrant() ? 123 : 96), [shore] { shore->submitSegment(244001003, 1500); });
            if (variant != 52)
                at(SimTime(100), [this] { satApp->submitSegment(shipId, 500); });
            at(SimTime(215), [=] {
                requireBulletin(shoreGrants == 1 && shoreFragments == 7 && sharedTerReceived == 7 && satelliteBulletinParts == 18,
                    "Missing live shore assignment, matched terrestrial fragments or satellite bulletin");
                expectResults(*shore, {VDE_SUCCESS});
                expectSegment(*peer, 244000001, 244001003, 1500);
                if (variant == 52)
                    requireBulletin(count(downlinks, 30) == 0 && shipApp->segments.empty(), "Satellite data in silent control");
                else {
                    // Separate successful reception from confirmation on the shared lower leg.
                    const bool confirmed = variant == 53 || variant == 60;
                    expectResults(*satApp, {confirmed ? VDE_SUCCESS : VDE_NO_ACK});
                    requireBulletin(count(uplinks, 29) == (variant == 60 ? 2 : confirmed ? 1 : 0), "Unexpected satellite confirmation");
                    if (variant == 60)
                        requireBulletin(sharedAcks == std::vector<simtime_t>{slotStart(5105), slotStart(5825)},
                            "Missing suppressed-burst report or final acknowledgment");
                    expectSegment(*shipApp, 1, shipId, 500);
                    const bool exclusive = variant == 53;
                    const auto first = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
                    const auto burst = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 30; });
                    const auto lead = SimTime(2, SIMTIME_MS);
                    requireBulletin(first != downlinks.end() && first->start == slotStart(4590) - lead &&
                        count(downlinks, 30) == 1 && burst->start == slotStart(lateShoreGrant() ? 5430 : 4710) - lead,
                        "Unexpected satellite assignment or transfer after live shore grant");
                    const auto grant = staticPtrCast<const VdeSatAllocation>(first->message);
                    const auto fragment = staticPtrCast<const VdeSatFragment>(burst->message);
                    requireBulletin(grant->getShips(0) == shipId && grant->getSessions(0) == fragment->getSessionId() &&
                        grant->getChannels(0) == (exclusive ? 3 : 27) && grant->getLinkIds(0) == (exclusive ? 25 : 28),
                        "Live shore grant selected the wrong satellite resource");
                }
                EV_INFO << "Live grant sharing passed\n";
            });
        }
        else if (scenario == "operational") {
            auto sender = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("terApp"));
            auto receiver = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 1)->getSubmodule("terApp"));
            const bool silent = variant == 15 || variant == 21;
            const bool exclusive = expectsExclusiveDownlink();
            const bool lost = variant == 16 || variant == 22 || variant == 37 || variant == 38;
            const bool senses = variant == 20 || variant == 26;
            if (!silent)
                at(SimTime(100), [this] { satApp->submitSegment(shipId, variant == 49 ? 900 : 500); });
            at(SimTime(125), [=] {
                for (int i = 0; i < 2; i++) {
                    auto mac = check_and_cast<VdeTerMac *>(network->getSubmodule("extra", i)->getSubmodule("terMac"));
                    auto board = mac->getActiveBoard();
                    requireBulletin(hasOperationalShore() ? board && board->value.duplex && std::get<0>(board->identity) == 244000001 :
                        !board, "Unexpected terrestrial controller or duplex mode");
                }
                auto port = network->getSubmodule("extra", 1)->getSubmodule("terRadio");
                requireBulletin(port->par("sensitivity").doubleValueInUnit("dBm") == (variant == 45 || variant == 46 ? -105 : -109),
                    "Unexpected terrestrial receiver sensitivity");
                sender->submit(244001003, 17);
            });
            at(SimTime(215), [=] {
                requireBulletin(satelliteBulletinParts == 18, "Missing satellite bulletin fragments");
                requireBulletin(terrestrialBulletins == (hasOperationalShore() ? 16 : 0),
                    "Unexpected terrestrial bulletin count");
                expectResults(*sender, {VDE_SUCCESS});
                requireBulletin(terEnd > terArrival && receiver->delivered.size() == (lost ? 0 : 1),
                    "Unexpected terrestrial transmission or delivery count");
                if (!lost) {
                    const auto& [source, destination, payload] = receiver->delivered.front();
                    requireBulletin(source == 244001002 && destination == 244001003 && payload == std::vector<uint8_t>(17, 0x5a),
                        "Wrong terrestrial service endpoints or payload");
                }
                if (silent)
                    requireBulletin(satEnd == SIMTIME_ZERO && sharedData.empty() && shipApp->segments.empty(),
                        "Unexpected satellite data in control");
                else {
                    requireBulletin(sharedData.size() == (exclusive ? 0 : 1) && satEnd > satArrival &&
                        (senses ? terArrival > satEnd : satArrival < terArrival && terEnd < satEnd),
                        "Wrong satellite overlap or terrestrial deferral at receiver");
                    const auto assignment = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
                    const auto data = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 30; });
                    requireBulletin(assignment != downlinks.end() && data != downlinks.end(), "Missing grant or satellite data");
                    const auto grant = staticPtrCast<const VdeSatAllocation>(assignment->message);
                    const auto fragment = staticPtrCast<const VdeSatFragment>(data->message);
                    // Figures 52–53. The ASC and DC1 start at minute slots
                    // 90 and 210. The satellite advances both bursts by 2 ms.
                    const auto lead = SimTime(2, SIMTIME_MS);
                    requireBulletin(assignment->start == slotStart(4590) - lead && data->start == slotStart(4710) - lead &&
                        grant->getShips(0) == shipId && grant->getChannels(0) == (exclusive ? 3 : 27) &&
                        grant->getLinkIds(0) == (exclusive ? 25 : 28) &&
                        grant->getSessions(0) != 0 && grant->getSessions(0) == fragment->getSessionId(),
                        "Shared downlink did not match the advertised allocation");
                    if (variant == 49) {
                        // A 900-byte segment fits one shared burst but requires two exclusive bursts.
                        const auto last = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 32; });
                        requireBulletin(fragment->getIndex() == 1 && last != downlinks.end() &&
                            last->start == slotStart(5430) - lead &&
                            std::count_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 31 || t.type == 32; }) == 1,
                            "Incorrect fragmentation after selecting pair A");
                        const auto terminal = staticPtrCast<const VdeSatFragment>(last->message);
                        requireBulletin(terminal->getSessionId() == fragment->getSessionId() && terminal->getIndex() == 1,
                            "Unexpected final fragment after selecting pair A");
                    }
                    expectSegment(*shipApp, 1, shipId, variant == 49 ? 900 : 500);
                }
                EV_INFO << "Operational sharing passed\n";
            });
        }
        else if (scenario == "shared" || scenario == "sharedInterference" || scenario == "sharedOutside") {
            const auto outside = scenario == "sharedOutside";
            const auto interference = scenario == "sharedInterference";
            if (outside) {
                auto peer = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 1)->getSubmodule("terApp"));
                auto origin = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("extra", 0)->getSubmodule("terApp"));
                at(SimTime(111680, SIMTIME_MS), [origin] { origin->submit(244001003, 17); });
                at(SimTime(215), [=] {
                    requireBulletin(defaultMessages == 2 && peer->delivered.size() == 2, "Missing default-map short data");
                    const std::string text = "Autonomous";
                    requireBulletin(peer->delivered[0] == std::make_tuple(shipId, 244001003u,
                        std::vector<uint8_t>(text.begin(), text.end())) &&
                        peer->delivered[1] == std::make_tuple(244001002u, 244001003u, std::vector<uint8_t>(17, 0x5a)),
                        "Incorrect default-map endpoints or payload");
                    expectResults(*origin, {VDE_SUCCESS});
                    if (variant == 1)
                        requireBulletin(sharedData.empty() && satApp->segments.empty(), "Uplink data in terrestrial control");
                    else
                        requireBulletin(std::find(sharedData.begin(), sharedData.end(), slotStart(4272)) != sharedData.end(),
                            "No simultaneous lower-band uplink in the upper RAC slot");
                    EV_INFO << "Default map sharing passed\n";
                });
                if (variant == 1)
                    return;
            }
            if (interference) {
                getParentModule()->getSubmodule("monitorRadio")->subscribe("packetSentToUpper", this);
                // Fix terrestrial timing independently of satellite presence. The first
                // satellite data burst begins at 125.598 s under this grant.
                auto data = makeShared<VdeTerAcknowledgment>();
                data->setSourceId(244000005);
                data->setDestinationId(244001009);
                for (int i = 0; i < 89; i++)
                    at(SimTime(125601, SIMTIME_MS) + SimTime(i * 2) / 75,
                        [this, data] { transmitTer(data, variant == 1 ? 161637500 : 161837500); });
                at(SimTime(215), [this] {
                    // Matched power/range pairs bracket the monitor's
                    // decoding threshold without satellite data. Near the
                    // threshold only the co-channel run loses the upper pair.
                    const auto range = getParentModule()->par("monitorRange").doubleValueInUnit("m");
                    // Matched 1 km runs bracket the co-channel transition
                    // at both inclined paths. These are local receiver outcomes.
                    const bool strong = terrestrialPower() == W(12.5) || terrestrialPower() == W(16e-6);
                    const bool upper = terrestrialPower() == W(range == 1000 ? 1.6e-6 : 1.6e-4) ||
                        terrestrialPower() == W(8e-6);
                    const auto site = getParentModule()->getSubmodule("monitorSite");
                    const bool vertical = site->par("initialElevation").doubleValueInUnit("deg") == 90;
                    const bool overhead = getParentModule()->par("altitude").doubleValueInUnit("m") == 1200000;
                    const size_t expected = strong || (upper && (variant != 0 || (vertical && overhead))) ? 89 : 0;
                    if (receivedTer.size() != expected || terrestrial.size() != 89)
                        throw cRuntimeError("Terrestrial monitor received %zu of %zu frames for variant %d",
                            receivedTer.size(), terrestrial.size(), variant);
                    for (size_t i = 0; i < receivedTer.size(); ++i)
                        requireBulletin(receivedTer[i] > terrestrial[i] && receivedTer[i] < terrestrial[i] + SimTime(2) / 75,
                            "Terrestrial reception outside the corresponding slot");
                    // A complete outage during the burst is a sufficient
                    // local interruption criterion. Matched controls must
                    // deliver all frames at the same power and geometry.
                    if (terrestrialPower() == W(8e-6) && variant == 0) {
                        requireBulletin(receivedTer.empty() && terrestrial.back() - terrestrial.front() == SimTime(176) / 75,
                            "Missing sustained terrestrial interruption");
                        EV_INFO << "All 89 terrestrial frames interrupted during the shared burst\n";
                    }
                    if (variant == 2) {
                        requireBulletin(sharedData.empty() && sharedAcks.empty(), "Satellite data in the terrestrial-only control");
                        EV_INFO << "Satellite sharing passed\n";
                    }
                });
                if (variant == 2)
                    return;
            }
            const bool duplex = variant >= 11;
            const auto up = outside || (variant >= 5 && !duplex);
            const auto destination = up ? 10 : shipId;
            const auto blocked = !interference && (variant == 1 || variant == 2 || variant == 3);
            auto sender = up ? shipApp : satApp;
            auto recipient = up ? satApp : shipApp;
            at(SimTime(100), [=] { sender->submitSegment(destination, outside ? 1200 : 500); });
            if (duplex && variant != 11) {
                // Upper ASC position 10 announces lane 1 for the next
                // three frames. The first pair C burst starts in frame 52.
                const VdesSlotClock clock;
                at(clock.atSlot((variant == 13 ? 48 : 51) * 90 + 60), [this] {
                    auto request = makeShared<VdeTerResourceRequest>();
                    request->setSourceId(244000001);
                    request->setOriginalSourceId(244000001);
                    request->setDestinationId(244001010);
                    request->setOriginalDestinationId(244001010);
                    auto grant = makeShared<VdeTerResourceAllocation>();
                    grant->setSourceId(244000001);
                    grant->setDestinationId(244001010);
                    // An uplink grant reverses the legs. Its reply
                    // occupies the upper DSCH at position 14 of lane 1.
                    grant->setTransmitChannel(variant == 14 ? 2 : 15);
                    grant->setReceiveChannel(variant == 14 ? 16 : 3);
                    transmitTer(grant, 161837500, variant == 14 ? nullptr : request);
                });
            }
            const auto announce = [this, up](bool renewal) {
                auto grant = makeShared<VdeTerResourceAllocation>();
                grant->setSourceId(244000002);
                grant->setDestinationId(244001010);
                grant->setLinkId(17);
                grant->setFrameDelay(1);
                grant->setTransmitChannel(up ? 7 : 13);
                grant->setReceiveChannel(up ? 8 : 14);
                auto acknowledgment = Ptr<VdeTerAcknowledgment>();
                if (renewal) {
                    acknowledgment = makeShared<VdeTerAcknowledgment>();
                    acknowledgment->setSourceId(grant->getSourceId());
                    acknowledgment->setDestinationId(grant->getDestinationId());
                }
                transmitTer(grant, 157237500, acknowledgment);
            };
            if (!up && !duplex && !interference && variant != 0) {
                at(SimTime(variant >= 3 ? 126240 : 133440, SIMTIME_MS), [announce] { announce(false); });
                if (variant == 3)
                    at(VdesSlotClock().atSlot(5039), [announce] { announce(true); });
                if (variant == 2) {
                    at(VdesSlotClock().atSlot(5105), [this] {
                        auto ack = makeShared<VdeSatDownlinkAck>();
                        ack->setSatelliteId(1);
                        ack->setShipId(shipId);
                        transmit(ack, 20);
                    });
                }
            }
            if (up && !outside && variant >= 6 && variant != 9) {
                const VdesSlotClock clock;
                const int initialFrame = variant == 6 || variant == 10 ? 46 : variant == 7 ? 45 : 42;
                at(clock.atSlot(initialFrame * 90 + 54), [announce] { announce(false); });
                if (variant == 7)
                    at(clock.atSlot(46 * 90 + 86), [announce] { announce(true); });
            }
            if (up && !outside) {
                const VdesSlotClock clock;
                at(clock.atSlot(4250), [this, clock] {
                    const auto ter = check_and_cast<const VdeTerMac *>(getParentModule()->getSubmodule("vessel")->getSubmodule("terMac"));
                    const auto board = ter->getActiveBoard();
                    requireBulletin(board && board->value.sharingSimplex && std::get<0>(board->identity) == 244000001,
                        "Uplink fixture did not decode an overlapping terrestrial board");
                    requireBulletin(ter->protectsSharedSatelliteUplink(clock.atSlot(4262), clock.atSlot(4263)) == (variant == 6 || variant == 7 || variant == 10),
                        "The contested uplink slot did not reflect the decoded active, renewed or expired grant");
                });
            }
            if (duplex) {
                at(SimTime(119), [this] {
                    const auto ter = check_and_cast<const VdeTerMac *>(getParentModule()->getSubmodule("vessel")->getSubmodule("terMac"));
                    const VdesSlotClock clock;
                    requireBulletin(ter->protectsSharedSatelliteDownlink(clock.atSlot(4465), clock.atSlot(4466)) == (variant == 13),
                        "Expiry control lacked a live downlink grant");
                });
                at(SimTime(125), [this] {
                    const auto ter = check_and_cast<const VdeTerMac *>(getParentModule()->getSubmodule("vessel")->getSubmodule("terMac"));
                    const auto board = ter->getActiveBoard();
                    requireBulletin(board && board->value.duplex, "Missing duplex board");
                    const VdesSlotClock clock;
                    requireBulletin(ter->protectsSharedSatelliteDownlink(clock.atSlot(4711), clock.atSlot(4712)) == (variant == 12),
                        "Wrong duplex grant at contested downlink");
                    requireBulletin(ter->protectsSharedSatelliteDownlink(clock.atSlot(4765), clock.atSlot(4766)) == (variant == 14),
                        "Wrong duplex grant at contested reply");
                });
            }
            if (!up && !duplex && !interference) {
                at(SimTime(136), [this, blocked] {
                    const auto ter = check_and_cast<const VdeTerMac *>(getParentModule()->getSubmodule("vessel")->getSubmodule("terMac"));
                    const auto board = ter->getActiveBoard();
                    requireBulletin(board && board->value.sharingSimplex && std::get<0>(board->identity) == 244000001,
                        "Shared-band fixture did not decode the selected shoreline map");
                    const VdesSlotClock clock;
                    requireBulletin(ter->protectsSharedSatelliteUplink(clock.atSlot(5105), clock.atSlot(5110)) == blocked,
                        "Unselected-shore grant did not control protection of the shared acknowledgment");
                    requireBulletin(ter->protectsSharedSatelliteUplink(clock.atSlot(5094), clock.atSlot(5095)),
                        "The lower-only map did not protect advertised ASC");
                });
            }
            if (duplex) {
                // Check the first reception before the DSCH opens. The
                // lower duplex RAC also constrains later acknowledgments.
                at(SimTime(130), [=] {
                    requireBulletin(sharedData.size() == 1 && sharedData.front() == SimTime(125598, SIMTIME_MS),
                        "Missing contested pair C data burst");
                    if (variant == 12 || variant == 14)
                        requireBulletin(recipient->segments.empty(), "Satellite data displaced a duplex assignment");
                    else
                        expectSegment(*recipient, 1, destination, 500);
                    EV_INFO << "Satellite sharing passed\n";
                });
                return;
            }
            at(SimTime(215), [=] {
                expectResults(*sender, {VDE_SUCCESS});
                expectSegment(*recipient, up ? shipId : 1, destination, outside ? 1200 : 500);
                if (!outside && up) {
                    if (variant == 5 || variant == 8 || variant == 9 || variant == 10) {
                        const auto grant = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
                        const auto data = std::find_if(uplinks.begin(), uplinks.end(), [](const auto& t) { return t.type == 30; });
                        requireBulletin(satelliteBulletinParts == 18 && grant != downlinks.end() && data != uplinks.end(),
                            "Incomplete uplink announcement or transfer");
                        const auto allocation = staticPtrCast<const VdeSatAllocation>(grant->message);
                        const auto fragment = staticPtrCast<const VdeSatFragment>(data->message);
                        requireBulletin(grant->start == slotStart(3780) - SimTime(2, SIMTIME_MS) &&
                            allocation->getShips(0) == shipId && allocation->getLinkIds(0) == 21 &&
                            allocation->getChannels(0) == (variant < 9 ? 31 : 7) && allocation->getSessions(0) != 0 &&
                            allocation->getSessions(0) == fragment->getSessionId() && data->start == slotStart(variant < 9 ? 4262 : 4260),
                            "Uplink assignment, satellite bulletin and actual data disagree");
                    }
                    requireBulletin(count(uplinks, 20) == 1 && count(downlinks, 12) >= 1 && count(downlinks, 13) >= 1,
                        "Missing uplink request, assignment or acknowledgment on the signaling channel");
                    if (variant == 9 || variant == 10) {
                        // Pair A is satellite-exclusive. The terrestrial grant in
                        // run 10 must not delay it relative to the clear run 9.
                        requireBulletin(sharedData.empty() && count(uplinks, 30) == 1 &&
                            count(uplinks, 31) == 5 && count(uplinks, 32) == 1,
                            "Exclusive-band control did not send the seven data fragments on pair A");
                        const VdesSlotClock clock;
                        // Figure 52. Pair A starts its last data block at
                        // minute slot 2010. The third burst coincides with
                        // the terrestrial lane that pair C must avoid.
                        int slot = 2250 + 2010;
                        for (const auto& tx : uplinks)
                            if (tx.type >= 30 && tx.type <= 32)
                                requireBulletin(tx.start == clock.atSlot(slot++), "Exclusive pair A was delayed by a terrestrial grant");
                        EV_INFO << "Satellite sharing passed\n";
                        return;
                    }
                }
                requireBulletin(!sharedData.empty(), "Missing shared pair C transmission");
                if (!up) {
                    requireBulletin(!sharedAcks.empty() && (!blocked ? sharedAcks.front() < SimTime(137) :
                        sharedAcks.front() > SimTime(137)), "The shared DSCH admission did not match the terrestrial grant");
                    if (!interference && !blocked)
                        requireBulletin(sharedAcks.front() == VdesSlotClock().atSlot(5105),
                            "Clear grant control missed the contested interval");
                    if (interference) {
                        const auto ack = std::find_if(uplinks.begin(), uplinks.end(), [](const auto& tx) { return tx.type == 29; });
                        const int expected = variant == 0 ? 2 : 1;
                        requireBulletin(terrestrial.size() == 89 && sharedFrames.size() == expected &&
                            terrestrial.front() == sharedData.front() + SimTime(3, SIMTIME_MS) &&
                            terrestrial.back() < sharedData.front() + SimTime(2392, SIMTIME_MS) &&
                            sharedFrames.front() == sharedFrames.back() && count(uplinks, 29) == expected &&
                            staticPtrCast<const VdeSatDownlinkAck>(ack->message)->getLoss(2) == (variant == 0 ? 255 : 254),
                            "Co-channel and separated-band delivery or retransmission differed");
                    }
                }
                else if (!outside) {
                    const VdesSlotClock clock;
                    requireBulletin(sharedData.size() >= 7, "The pair-C uplink omitted required fragments");
                    for (auto start : sharedData) {
                        const auto slot = clock.slotAt(start);
                        if (variant == 6 || variant == 7)
                            requireBulletin(slot / 90 != 47 || slot % 6 != 2, "Shared uplink RF entered the protected terrestrial lane");
                    }
                    if (variant == 5 || variant == 8)
                        requireBulletin(sharedData.front() == clock.atSlot(4262), "Free or released uplink missed the reference slot");
                    else
                        requireBulletin(sharedData.front() > clock.atSlot(4262), "Contested pair-C uplink did not defer");
                }
                EV_INFO << "Satellite sharing passed\n";
            });
        }
    }

    void continueAndReuseDownlink(const Ptr<const VdeSatAllocation>& grant, simtime_t start)
    {
        const auto first = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& tx) { return tx.type == 30; });
        requireBulletin(first != downlinks.end(), "Missing original downlink fragment");
        const auto original = staticPtrCast<const VdeSatFragment>(first->message);
        requireBulletin(grant->getSessions(0) == original->getSessionId(), "Continuing grant changed the session ID");
        auto fresh = makeShared<VdeSatFragment>(*original);
        fresh->setPayload(VdeTerUnsignedSegment::HEADER_BYTES, 0x5a);
        const VdesSlotClock clock(946684800);
        const auto& map = vessel->getSlotMap();
        const auto lead = VdeSatMac::downlinkLead();
        const auto frame = map.subframeAt(clock.slotAt(start + lead));
        const auto continuing = map.dataChannel(frame, grant->getChannels(0));
        const auto reassigned = map.dataChannel(frame + 4, grant->getChannels(0));
        const auto nextAsc = map.inSubframe(VdeSatSlotFunction::ASC, frame + 4);
        requireBulletin(continuing && reassigned && nextAsc, "Missing mapped retention or reuse opportunities");
        at(clock.atSlot(continuing->first) - lead, [this, original] { transmit(original, 25, "interfering"); });
        at(clock.atSlot(nextAsc->first) - lead, [this, grant] {
            requireBulletin(shipApp->segments.size() == 1, "The duplicate produced a second application delivery");
            transmit(grant, 32, "interfering");
        });
        at(clock.atSlot(reassigned->first) - lead, [this, fresh] { transmit(fresh, 25, "interfering"); });
    }

    void expectBroadcastExpiry()
    {
        std::vector<simtime_t> grants;
        for (const auto& tx : downlinks)
            if (tx.type == 12)
                grants.push_back(tx.start);
        requireBulletin(grants.size() == 4, "Expected four grants before checking broadcast expiry");
        const VdesSlotClock clock(946684800);
        const auto& map = vessel->getSlotMap();
        const auto lead = VdeSatMac::downlinkLead();
        const auto lastReceivedFrame = map.subframeAt(clock.slotAt(grants[variant == 2 ? 3 : 2] + lead));
        const auto expiryAsc = map.inSubframe(VdeSatSlotFunction::ASC, lastReceivedFrame + 1);
        const auto& controlMode = getVdesPhyMode(32);
        requireBulletin(expiryAsc && expiryAsc->length >= controlMode.slots, "Missing broadcast expiry opportunity");
        const auto lastAscSlot = expiryAsc->first + (expiryAsc->length / controlMode.slots - 1) * controlMode.slots;
        broadcastExpiry = clock.atSlot(lastAscSlot) - lead + controlMode.getDuration() + VdeSatMac::maximumArrivalDelay();
        at(broadcastExpiry - SimTime::fromRaw(1), [this] {
            const auto fes = getSimulation()->getFES();
            for (int i = 0; i < fes->getLength(); i++) {
                const auto message = dynamic_cast<const cMessage *>(fes->get(i));
                if (message && message->getArrivalModule() == vessel && message->isName("VDE-SAT resource access") &&
                    message->getArrivalTime() == broadcastExpiry) {
                    requireBulletin(shipApp->segments.empty(), "Incomplete broadcast was delivered before expiry");
                    return;
                }
            }
            throw cRuntimeError("Incomplete broadcast receiver did not schedule its ASC expiry");
        });
    }

    void reuseBroadcastSession()
    {
        std::vector<const Transmission *> grants;
        for (const auto& tx : downlinks)
            if (tx.type == 12)
                grants.push_back(&tx);
        requireBulletin(grants.size() == 4 && lostControls == 1, "Broadcast did not send four grants with exactly one induced loss");
        const auto grant = staticPtrCast<const VdeSatAllocation>(grants.back()->message);
        const auto finalFragment = staticPtrCast<const VdeSatFragment>(downlinks.back().message);
        const int linkId = grant->getLinkIds(0);
        requireBulletin(grant->getShips(0) == 0 && grant->getSessions(0) == finalFragment->getSessionId() && linkId == 25,
            "Final broadcast grant did not match the broadcast fragment");

        const auto secondReceiver = check_and_cast<VdeSatSocketProbe *>(getParentModule()->getSubmodule("extra", 0)->getSubmodule("satApp"));
        const VdesSlotClock clock(946684800);
        const auto& map = vessel->getSlotMap();
        const auto lead = VdeSatMac::downlinkLead();
        const auto frame = map.subframeAt(clock.slotAt(grants.back()->start + lead));
        const auto reuseAsc = map.inSubframe(VdeSatSlotFunction::ASC, frame + 2);
        const auto data = map.dataChannel(frame + 2, grant->getChannels(0));
        requireBulletin(reuseAsc && data, "Missing broadcast reuse opportunity");

        at(clock.atSlot(reuseAsc->first) - lead, [this, grant, secondReceiver] {
            expectResults(*satApp, {VDE_SUCCESS});
            expectSegment(*secondReceiver, 1, 0, 1900);
            requireBulletin(shipApp->segments.empty() && count(downlinks, 32) == 1 && count(uplinks, 29) == 0 &&
                std::get<2>(satApp->results.front()) == finalBroadcastRfEnd,
                "Original broadcast delivered incomplete data, sent an ACK, or completed outside the final RF end");
            transmit(grant, 32, "interfering");
        });

        // A shorter segment on the same ID conflicts with the original fragment count and bytes.
        std::vector<uint8_t> payload(freshBroadcastSize);
        for (int i = 0; i < freshBroadcastSize; i++)
            payload[i] = (i + freshBroadcastOffset) % 251;
        const auto encoded = VdeTerUnsignedSegment::encode(1, payload);
        auto fresh = makeShared<VdeSatFragment>(*finalFragment);
        fresh->setMessageType(30);
        fresh->setIndex(0);
        fresh->setPayloadArraySize(encoded.size());
        fresh->setChunkLength(B(15 + encoded.size()));
        for (size_t i = 0; i < encoded.size(); i++)
            fresh->setPayload(i, encoded[i]);
        const auto start = clock.atSlot(data->first) - lead;
        at(start, [this, fresh, linkId] { transmit(fresh, linkId, "interfering"); });
    }

    void suppressReception(const ITransmission& tx, const char *nodeName, int index = -1)
    {
        auto receiver = check_and_cast<IRadio *>(getParentModule()->getSubmodule(nodeName, index)->
            getSubmodule("satRadio")->getSubmodule("receiver"));
        const auto arrival = medium->getArrival(receiver, &tx);
        at(arrival->getStartTime() - SimTime::fromRaw(1), [receiver] { receiver->setRadioMode(IRadio::RADIO_MODE_OFF); });
        at(arrival->getEndTime() + SimTime::fromRaw(1), [receiver] { receiver->setRadioMode(IRadio::RADIO_MODE_RECEIVER); });
    }

    void intercept(const ITransmission& tx, const Ptr<const VdeSatMessage>& message, bool ship)
    {
        const auto type = message->getMessageType();
        if (scenario == "downlinkHistory" && variant >= 8) {
            observeConcurrentDownlinks(tx, type);
            return;
        }
        if ((scenario == "downlinkHistory" || scenario == "downlinkLimit") && type == 29)
            verifyDownlinkMasks(*tx.getPacket());
        if (scenario == "uplinkHistory") {
            interceptUplinkHistory(tx, message);
            return;
        }
        if (scenario == "downlinkHistory") {
            interceptDownlinkHistory(tx, type);
            return;
        }
        if (scenario == "downlinkLimit") {
            if (type == 29) {
                const int ordinal = count(uplinks, 29);
                constexpr int initialLosses[] = {1, 2, 2, 3, 2, 1, 3, 4};
                if (ordinal <= initialLosses[variant] || (variant == 4 && (ordinal == 4 || ordinal == 5))) {
                    suppressReception(tx, "satellite");
                    ++lostControls;
                }
            }
            return;
        }
        if (scenario == "finalAckTimeout") {
            if (lostControls == 0 && type == (variant == 0 ? 13 : 29)) {
                finalAckDeadline = tx.getEndTime() + VdeSatMac::maximumArrivalDelay();
                if (variant == 0) {
                    const auto ack = staticPtrCast<const VdeSatUplinkAck>(message);
                    requireBulletin(ack->getRenewal() == 0, "The final uplink ACK advertised a continuation");
                    const VdesSlotClock clock(946684800);
                    const auto lead = VdeSatMac::downlinkLead();
                    const auto& map = vessel->getSlotMap();
                    const auto ackSlot = clock.slotAt(tx.getStartTime() + lead);
                    const auto frame = map.subframeAt(ackSlot);
                    const auto asc = map.inSubframe(VdeSatSlotFunction::ASC, frame);
                    const int controlSlots = 15;
                    requireBulletin(asc && asc->length >= controlSlots, "Missing final uplink ACK window");
                    const auto grantRecord = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& record) {
                        return record.type == 12;
                    });
                    requireBulletin(grantRecord != downlinks.end(), "Missing uplink grant");
                    const auto grant = staticPtrCast<const VdeSatAllocation>(grantRecord->message);
                    const auto data = map.dataChannel(frame - 1, grant->getChannels(0));
                    requireBulletin(grant->getLinkIds(0) == 21 && data && data->length > 0 && data->length < 200,
                        "The uplink grant did not limit the fixture to fewer than 200 fragment positions");
                    const auto lastSlot = asc->first + (asc->length / controlSlots - 1) * controlSlots;
                    finalAckDeadline += clock.atSlot(lastSlot) - clock.atSlot(ackSlot);
                }
                else {
                    const auto ack = staticPtrCast<const VdeSatDownlinkAck>(message);
                    requireBulletin((ack->getLoss(2) & 1) == 0, "The final downlink ACK did not confirm the fragment");
                }
                suppressReception(tx, variant == 0 ? "vessel" : "satellite");
                lostControls++;
            }
            return;
        }
        if (scenario == "sharedInterference" && type == 30 && lostControls++ == 0) {
            requireBulletin(variant != 2 && simTime() == SimTime(125598, SIMTIME_MS), "Unexpected satellite reference burst");
            return;
        }
        if (scenario == "reassign" && type == 13 && count(downlinks, 13) == 1) {
            requireBulletin(staticPtrCast<const VdeSatUplinkAck>(message)->getRenewal() > 0, "No renewal to interrupt");
            const auto initial = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
            requireBulletin(initial != downlinks.end(), "Missing grant");
            auto grant = makeShared<VdeSatAllocation>(*staticPtrCast<const VdeSatAllocation>(initial->message));
            grant->setShips(0, variant == 1 ? shipId : shipId + 1);
            if (variant == 1)
                grant->setSessions(0, grant->getSessions(0) == 1 ? 2 : 1);
            grant->setChannels(0, variant == 2 ? 6 : 7);
            at(slotStart(3795) - SimTime(2, SIMTIME_MS), [this, grant] { transmit(grant, 32, "interfering"); });
            return;
        }
        if (scenario == "rollover") {
            if (type == 13 && variant >= 2) {
                // Replace only the first reply in the next ASC opportunity.
                // The ship receives no more feedback, even after delivery.
                suppressReception(tx, "vessel");
                if (++lostControls == 1) {
                    auto ack = makeShared<VdeSatUplinkAck>(*staticPtrCast<const VdeSatUplinkAck>(message));
                    ack->setRenewal(rolloverRenewal());
                    at(tx.getStartTime() + SimTime(400, SIMTIME_MS), [this, ack] { transmit(ack, 32, "interfering"); });
                }
                return;
            }
            if (type == 13 && variant == 1 && intercepted == 1) {
                ++lostControls;
                suppressReception(tx, "vessel");
            }
            if (type == 13 && intercepted++ == 0) {
                const VdesSlotClock clock(946684800);
                const auto& map = vessel->getSlotMap();
                const auto frame = map.subframeAt(clock.slotAt(simTime() + VdeSatMac::downlinkLead()));
                for (int i = 1; i < 7; i++) {
                    const auto asc = map.inSubframe(VdeSatSlotFunction::ASC, frame + i);
                    for (int j = 0; j < 6; j++)
                        at(clock.atSlot(asc->first + 15 * j) - SimTime(5, SIMTIME_MS), [this] { transmitShort(); });
                }
            }
            return;
        }
        const auto allocatedCase = scenario == "segmentUplink" || scenario == "segmentDownlink" ||
            scenario == "segmentBroadcast" || scenario == "allocation" || scenario == "retry";
        if (allocatedCase) {
            if (scenario == "segmentDownlink" && variant == 5 && type == 12 && count(downlinks, 12) == 2)
                continueAndReuseDownlink(staticPtrCast<const VdeSatAllocation>(message), tx.getStartTime());
            const auto lostType = scenario == "allocation" ? 12 : scenario == "retry" ? 30 :
                scenario == "segmentBroadcast" && variant == 2 ? 32 :
                scenario == "segmentBroadcast" && variant == 3 && count(downlinks, 12) == 4 ? 12 :
                scenario == "segmentDownlink" && variant == 2 ? 12 :
                scenario == "segmentDownlink" && variant >= 4 ? 29 :
                (scenario == "segmentUplink" && variant == 2) || (scenario == "segmentDownlink" && variant == 3) ? 30 : -1;
            const auto budget = scenario == "allocation" ? 4 : 1;
            if (type == lostType && lostControls < budget) {
                lostControls++;
                if (scenario == "segmentBroadcast") {
                    suppressReception(tx, "vessel");
                    expectBroadcastExpiry();
                }
                else {
                    const auto mode = type == 12 ? 32 : type == 29 ? 20 : ship ? 21 : 25;
                    at(simTime() + SimTime::fromRaw(1), [this, message, mode, ship] {
                        transmit(message, mode, ship ? "uplink" : "interfering");
                    });
                }
            }
            if (scenario == "segmentBroadcast" && type == 32) {
                finalBroadcastRfEnd = tx.getEndTime();
                if (variant >= 2)
                    reuseBroadcastSession();
            }
            return;
        }
        if (variant == 0)
            return;
        if (scenario == "quota" && type == 23 && count(uplinks, 23) == 3) {
            const auto time = variant == 2 ? tx.getStartTime() + SimTime(1, SIMTIME_MS) : tx.getEndTime() + SimTime(1, SIMTIME_MS);
            at(time, [this] { operateVessel(variant == 2 ? static_cast<LifecycleOperation *>(new ModuleCrashOperation()) :
                                                               static_cast<LifecycleOperation *>(new ModuleStopOperation())); });
            at(time + SimTime(1), [this] { operateVessel(new ModuleStartOperation()); });
            return;
        }
        const auto target = scenario == "uplink" ? 34 : scenario == "downlink" ? 36 : scenario == "paging" && variant == 1 ? 21 : -1;
        if (type != target || intercepted != 0)
            return;
        intercepted++;
        const auto mode = ship ? 20 : 32;
        at(simTime() + SimTime::fromRaw(1), [this, message, mode] { transmit(message, mode, mode == 20 ? "uplink" : "interfering"); });
        if (target != 21 && variant != 1) {
            const VdesSlotClock clock(946684800);
            const auto& map = vessel->getSlotMap();
            const auto slot = clock.slotAt(simTime() + (ship ? SIMTIME_ZERO : VdeSatMac::downlinkLead()));
            const auto offset = scenario == "uplink" ? (variant == 2 ? 1 : 0) : (variant == 2 ? 2 : 1);
            const auto block = map.inSubframe(ship ? VdeSatSlotFunction::RAC : VdeSatSlotFunction::ASC, map.subframeAt(slot) + offset);
            const auto stride = ship ? 5 : 15;
            const auto final = block->first + (block->length / stride - 1) * stride;
            auto ack = makeShared<VdeSatShortAck>(*staticPtrCast<const VdeSatShortAck>(message));
            ack->setNack(0, variant == 3);
            at(clock.atSlot(final) - (ship ? SIMTIME_ZERO : VdeSatMac::downlinkLead()), [this, ack, mode] { transmit(ack, mode); });
        }
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    virtual void initialize(int stage) override
    {
        if (stage != INITSTAGE_LAST)
            return;
        auto network = getParentModule();
        auto ship = network->getSubmodule("vessel");
        vessel = check_and_cast<VdeSatMac *>(ship->getSubmodule("satMac"));
        coordinator = check_and_cast<VdesTransmissionCoordinator *>(ship->getSubmodule("coordinator"));
        const auto radioMedium = network->getSubmodule("radioMedium");
        medium = check_and_cast<IRadioMedium *>(radioMedium);
        satelliteReceiver = check_and_cast<const IRadio *>(network->getSubmodule("satellite")->getSubmodule("satRadio")->getSubmodule("receiver"));
        radioMedium->subscribe(IRadioMedium::signalAddedSignal, this);
        scenario = par("scenario").stdstringValue();
        variant = par("variant");
        if (scenario == "training") {
            auto receiver = ship->getSubmodule("satRadio")->getSubmodule("receiver");
            receiver->subscribe("bulletinCodes", this);
            receiver->subscribe("bulletinSS0Offset", this);
            receiver->subscribe("bulletinSS1Offset", this);
            if (variant >= 3)
                receiver->subscribe("packetSentToUpper", this);
            const auto first = makeBulletin(1, 0, 5).encode().front();
            const auto second = makeBulletin(2, 0, 5, 2).encode().front();
            at(SimTime(1), [=] { transmit(first, 32); });
            at(SimTime(2), [=] { transmit(second, 32, "interfering"); });
            at(SimTime(3), [=] {
                transmit(first, 32);
                transmit(second, 32, "interfering");
            });
            if (variant >= 3) {
                const auto third = makeBulletin(3, 0, 5, 3).encode().front();
                const auto fourth = makeBulletin(4, 0, 5, 4).encode().front();
                at(SimTime(4), [=] { transmit(third, 32, "third"); });
                at(SimTime(5), [=] { transmit(fourth, 32, "fourth"); });
                // Keep the four 390 ms bursts overlapping, staggered in case 4.
                const auto step = SimTime(variant == 4 ? 1 : 0, SIMTIME_MS);
                at(SimTime(6), [=] { transmit(first, 32); });
                at(SimTime(6) + step, [=] { transmit(second, 32, "interfering"); });
                at(SimTime(6) + 2 * step, [=] { transmit(third, 32, "third"); });
                at(SimTime(6) + 3 * step, [=] { transmit(fourth, 32, "fourth"); });
                if (variant == 3) {
                    // Four 390 ms bursts overlap for the final 90 ms of
                    // the first burst. Rotate which satellite arrives first.
                    const std::array<Ptr<const VdeSatMessage>, 4> frames{first, second, third, fourth};
                    const char *paths[] = {nullptr, "interfering", "third", "fourth"};
                    for (int lead = 0; lead < 4; ++lead)
                        for (int order = 0; order < 4; ++order) {
                            const int index = (lead + order) % 4;
                            at(SimTime(7 + lead) + SimTime(100 * order, SIMTIME_MS),
                                [this, frame = frames[index], path = paths[index]] { transmit(frame, 32, path); });
                        }
                }
                if (variant >= 5) {
                    for (int omit = 0; omit < 4; ++omit)
                        at(SimTime(7 + omit), [=] {
                            if (omit != 0)
                                transmit(first, 32);
                            if (omit != 1)
                                transmit(second, 32, "interfering");
                            if (omit != 2)
                                transmit(third, 32, "third");
                            if (omit != 3)
                                transmit(fourth, 32, "fourth");
                        });
                }
                at(SimTime(11), [this] {
                    std::set<int> isolated;
                    for (int t : {1, 2, 4, 5}) {
                        requireBulletin(trainingSources.at(t).size() == 1, "Missing isolated radio control");
                        isolated.insert(*trainingSources.at(t).begin());
                    }
                    requireBulletin(trainingSources.size() == (variant == 4 ? 6 : 10) && isolated.size() == 4 && trainingSources.at(6) == isolated &&
                        trainingSources.at(3) == std::set<int>{*trainingSources.at(1).begin(), *trainingSources.at(2).begin()},
                        "Unexpected training radio identities");
                    requireBulletin(trainingBlocks.size() == 4, "Expected four distinct bulletin blocks");
                    for (int t : {1, 2, 4, 5})
                        requireBulletin(decodedTraining[t] == trainingSources.at(t), "Missing isolated bulletin at the ship");
                    // Report overlap separately. The acquisition mask identifies codes, not decoded payloads.
                    EV_INFO << "Decoded overlapping bulletins: " << decodedTraining[3].size() << "/2 and "
                            << decodedTraining[6].size() << "/4\n";
                    // Cases 10..14 exchange SS0 and SS1. A detector that
                    // always sets bit zero must fail the all-SS1 controls.
                    const int common = variant < 10 ? 1 : 2;
                    const int rare = 3 - common;
                    const int position = variant < 10 ? variant - 5 : variant - 10;
                    const int first = position == 0 ? rare : common;
                    const int second = variant < 5 || position == 1 ? rare : common;
                    const int third = position == 2 ? rare : common;
                    const int fourth = variant < 5 || position == 3 ? rare : common;
                    const auto combined = first | second | third | fourth;
                    std::vector<intval_t> expected{first, second, first | second, third, fourth, combined};
                    if (variant == 3 || variant == 4) {
                        // 4200 symbols/s, 8 chips per symbol. At 1 ms spacing
                        // the four starts round to 0, 34, 67 and 101 chips.
                        // With aligned arrivals only two codes are resolvable.
                        std::multiset<std::pair<int, int>> peaks{{0, 0}, {1, 0}};
                        if (variant == 4)
                            peaks = {{0, 0}, {1, 34}, {0, 67}, {1, 101}};
                        requireBulletin(trainingPeaks[6] == peaks, "Wrong four-source correlation peaks");
                        for (int i : {1, 2, 4, 5})
                            requireBulletin(trainingPeaks[i] == std::multiset<std::pair<int, int>>{{i == 2 || i == 5, 0}},
                                "Wrong isolated training peak");
                    }
                    if (variant == 3) {
                        // This compares the observed capture policy. A6-5
                        // does not require decoding every overlapping payload.
                        constexpr int controls[] = {1, 2, 4, 5};
                        for (int lead = 0; lead < 4; ++lead) {
                            requireBulletin(trainingSources.at(7 + lead) == isolated &&
                                decodedTraining[7 + lead] == trainingSources.at(controls[lead]),
                                "Staggered overlap did not deliver only the leading bulletin");
                            expected.push_back(lead % 2 ? 2 : 1);
                        }
                    }
                    if (variant >= 5) {
                        // Removing a unique code clears its bit.
                        constexpr int isolatedTimes[] = {1, 2, 4, 5};
                        for (int omit = 0; omit < 4; ++omit) {
                            auto remaining = isolated;
                            remaining.erase(*trainingSources.at(isolatedTimes[omit]).begin());
                            requireBulletin(trainingSources.at(7 + omit) == remaining, "Wrong radio omitted from overlap");
                            expected.push_back(position == omit ? common : combined);
                        }
                    }
                    requireBulletin(acquisitions == expected, "Training mask did not track the active radios");
                    EV_INFO << "Satellite training passed\n";
                });
                return;
            }
            at(SimTime(4), [this] {
                const auto secondCode = variant == 1 ? 1 : 2;
                const auto combined = variant == 2 ? 0 : (1 | secondCode);
                requireBulletin(acquisitions.size() == 3 && acquisitions[0] == 1 && acquisitions[1] == secondCode &&
                    std::all_of(acquisitions.begin() + 2, acquisitions.end(), [combined](auto value) { return value == combined; }),
                    "Incorrect satellite training acquisition");
                EV_INFO << "Satellite training passed\n";
            });
            return;
        }
        if (scenario != "guard" && scenario != "broadcast" && scenario != "reception") {
            setupAccess();
            return;
        }
        if (scenario == "guard") {
            network->getSubmodule("satellite")->getSubmodule("satRadio")->getSubmodule("receiver")->subscribe("packetSentToUpper", this);
            const VdesSlotClock clock;
            satApp = check_and_cast<VdeSatSocketProbe *>(network->getSubmodule("satellite")->getSubmodule("satApp"));
            uint8_t sequence = 0;
            for (int end : {810, 1530, 2250, 3060, 3780, 4500}) {
                guardSequences.push_back(sequence);
                at(clock.atSlot(end - 10), [this, sequence] { transmitShort(sequence); });
                // Keep later sequence numbers fixed when isolating the one
                // illegal uplink that can block the first bulletin at 59.998 s.
                if (end != 2250 || (variant != 3 && variant != 4)) {
                    guardSequences.push_back(sequence + 1);
                    at(clock.atSlot(end - 5), [this, sequence] { transmitShort(sequence + 1); });
                }
                sequence += 2;
            }
            const bool active = (variant >= 1 && variant <= 4) || variant == 7;
            at(SimTime(62300, SIMTIME_MS), [this, active] {
                requireBulletin(downlinks.size() == (active ? 6u : 0u), "Unexpected first bulletin transmission count");
                for (size_t i = 0; i < downlinks.size(); ++i)
                    requireBulletin(downlinks[i].type == int(i + 1) &&
                        downlinks[i].start == SimTime(59998 + 400 * int(i), SIMTIME_MS), "Wrong first bulletin fragment or time");
            });
            at(SimTime(63), [this, active] {
                const auto board = vessel->getActiveBoard();
                requireBulletin(active ? board && board->value.start->getVersion() == 1 : !board, "Unexpected bulletin activation");
            });
            at(SimTime(120.5), [this, active] {
                requireBulletin(observedGuards == guardSequences.size() && receivedGuards == guardSequences.size(),
                    "Missing guard-boundary transmissions or receptions");
                std::vector<int> received;
                for (const auto& [source, destination, payload] : satApp->delivered) {
                    requireBulletin(source == 244001001 && destination == 1 && payload.size() == 1, "Wrong guard probe");
                    received.push_back(payload.front());
                }
                const std::vector<int> expected = active ? std::vector<int>{6, 8, 10} : std::vector<int>{};
                if (received != expected)
                    throw cRuntimeError("Guard admission delivered %zu probes, first %d, last %d", received.size(),
                        received.empty() ? -1 : received.front(), received.empty() ? -1 : received.back());
                if (active)
                    EV << "RAC delivery matched the board\n";
                else if (variant != 0)
                    EV << "Guard overlap blocked the first bulletin and delivery\n";
                EV_INFO << "Satellite guard arrival passed\n";
            });
            return;
        }
        if (scenario == "broadcast") {
            const auto disrupted = par("disrupt").boolValue();
            if (disrupted)
                at(SimTime(60394, SIMTIME_MS), [this] { transmitShort(); });
            at(SimTime(63), [this, disrupted] {
                expectSettings(disrupted ? 0 : 1, 0, 12, 3);
                requireBulletin(downlinks.size() == (disrupted ? 1 : 6), "A denied fragment did not abandon its bulletin window");
            });
            at(SimTime(123), [this, disrupted] {
                expectSettings(1, 0, 12, 3);
                const auto prefix = disrupted ? 1 : 6;
                requireBulletin(downlinks.size() == static_cast<size_t>(prefix + 6), "Next BBSC did not send a complete bulletin");
                for (int i = 0; i < 6; i++) {
                    const auto& tx = downlinks[prefix + i];
                    requireBulletin(tx.type == i + 1 && tx.start == SimTime(119998 + i * 400, SIMTIME_MS), "Wrong bulletin fragment or RF opportunity");
                }
                EV_INFO << "Satellite bulletin broadcast passed\n";
            });
            return;
        }
        const auto announce = [this](int nominal, int version, int start, int lifetime, int omitted) {
            const auto fragments = makeBulletin(version, start, lifetime).encode();
            for (int i = 0; i < 6; i++)
                if (i != omitted)
                    at(SimTime(nominal * 1000 - 2 + i * 400, SIMTIME_MS), [this, fragment = fragments[i]] { transmit(fragment, 32); });
        };
        network->getSubmodule("vessel")->getSubmodule("satRadio")->getSubmodule("receiver")->subscribe("packetSentToUpper", this);
        for (const int seconds : {150, 210, 300}) {
            const auto time = SimTime(seconds);
            const auto tick = SimTime::fromRaw(1);
            at(time - tick, [this] { expectReceptionVersion(); });
            at(time, [this] { expectReceptionVersion(); });
            at(time + tick, [this] { expectReceptionVersion(); });
        }
        announce(60, 1, 0, 5, -1);
        announce(120, 2, 150, 1, -1);
        announce(180, 3, 180, 4, 3);
        at(SimTime(59), [this] {
            expectSettings(0, 0, 12, 3);
            using Service = IVdesOwnTransmissionState::Service;
            const auto start = SimTime(59998, SIMTIME_MS);
            requireBulletin(!coordinator->canAccess(Service::TER, start, start + SimTime(1, SIMTIME_MS)) &&
                !coordinator->canAccess(Service::ASM, start, start + SimTime(1, SIMTIME_MS)) &&
                coordinator->canAccess(Service::TER, SimTime(63), SimTime(64)), "Discovery BBSC did not exclude local candidates");
        });
        at(SimTime(62398, SIMTIME_MS), [this] { transmit(makeMacControl(1, 2), 32); });
        at(SimTime(122398, SIMTIME_MS), [this] { transmit(makeMacControl(2, 255), 32); });
        at(SimTime(122798, SIMTIME_MS), [this] { transmit(makeMacControl(1, 1, 4), 32); });
        at(SimTime(63), [this] { expectSettings(1, 2); });
        at(SimTime(149), [this] { expectSettings(1, 2); });
        at(SimTime(151), [this] { expectSettings(2, 255); });
        at(SimTime(183), [this] { expectSettings(2, 255); });
        at(SimTime(211), [this] { expectSettings(1, 2); });
        at(SimTime(301), [this] {
            expectSettings(0, 0, 12, 3);
            requireBulletin(receivedSbbFragments == 17, "Missing complete or deliberately incomplete SBB receive observations");
            requireBulletin(terrestrial.size() == 1 && terrestrial.front() >= SimTime(62409, SIMTIME_MS) &&
                terrestrial.front() < SimTime(70), "TER did not defer beyond acquisition and then reach RF");
            EV_INFO << "Satellite bulletin activation and fallback passed\n";
        });
    }

    virtual void handleMessage(cMessage *message) override
    {
        auto action = actions.extract(message);
        delete message;
        action.mapped()();
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, intval_t value, cObject *) override
    {
        if (signal == registerSignal("bulletinSS0Offset") || signal == registerSignal("bulletinSS1Offset"))
            trainingPeaks[simTime().inUnit(SIMTIME_S)].emplace(signal == registerSignal("bulletinSS1Offset"), value);
        if (signal == registerSignal("bulletinCodes")) {
            const auto sent = SimTime(1 + int(acquisitions.size()));
            requireBulletin(simTime() > sent + SimTime(390, SIMTIME_MS) && simTime() < sent + SimTime(400, SIMTIME_MS),
                "Acquisition did not coincide with the end of the received Link ID 32 burst");
            acquisitions.push_back(value);
        }
    }

    virtual void receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *) override
    {
        if (signal == registerSignal("packetSentToUpper")) {
            const auto packet = check_and_cast<const Packet *>(value);
            if (scenario == "downlink" && variant == 5) {
                const auto data = dynamicPtrCast<const VdeSatShortDownlink>(decodeVdeSatFrame(32, *packet));
                if (data && data->getMessageType() == 16) {
                    const auto index = receivedAscSlots++;
                    const auto slot = (index < 6 ? 3060 : 3780) + 15 * (index % 6);
                    const auto start = packet->getTag<SignalTimeInd>()->getStartTime();
                    requireBulletin(index < 12 && !packet->hasBitError() && VdesSlotClock().slotAt(start) == slot &&
                        data->getSatelliteId() == 1 && data->getShipId() == shipId + (index % 2) &&
                        data->getPayloadArraySize() == 1 && data->getPayload(0) == 10 + index,
                        "The ship receiver missed or misidentified a short downlink in an ASC opportunity");
                }
                return;
            }
            if (scenario == "reception") {
                const auto message = decodeVdeSatFrame(32, *packet);
                requireBulletin(!packet->hasBitError() && message, "Invalid received satellite bulletin or control");
                if (message->getMessageType() <= 6) {
                    constexpr int parts[]{1, 2, 3, 4, 5, 6, 1, 2, 3, 4, 5, 6, 1, 2, 3, 5, 6};
                    requireBulletin(receivedSbbFragments < std::size(parts) && message->getMessageType() == parts[receivedSbbFragments],
                        "Wrong fragment order in the received satellite bulletins");
                    ++receivedSbbFragments;
                }
                Enter_Method_Silent();
                at(simTime() + SimTime::fromRaw(1), [this] { expectReceptionVersion(); });
                return;
            }
            if (scenario == "lowerGrant" || scenario == "liveGrant") {
                const auto data = dynamicPtrCast<const VdeTerDataFragment>(decodeVdeTerFrame(*packet));
                if (data) {
                    requireBulletin(!packet->hasBitError() && sharedTerReceived < sharedTerFragments.size(),
                        "Unexpected or damaged terrestrial fragment at the intended receiver");
                    const auto& [end, bytes] = sharedTerFragments[sharedTerReceived++];
                    requireBulletin(packet->peekDataAsBytes()->getBytes() == bytes && simTime() >= end &&
                        simTime() < end + SimTime(1, SIMTIME_MS), "Terrestrial reception did not match the transmitted shared-resource fragment");
                }
                return;
            }
            if (scenario == "guard") {
                const auto data = dynamicPtrCast<const VdeSatShortUplink>(decodeVdeSatFrame(20, *packet));
                requireBulletin(!packet->hasBitError() && data && data->getData() == guardSequences.at(receivedGuards), "Wrong guard probe at receiver");
                ++receivedGuards;
                return;
            }
            if (scenario == "paging" && variant >= 5 && !packet->hasBitError()) {
                // Figure 52. Identify the ASC from arrival time independently
                // of the board implementation. The 600 km propagation delay
                // exceeds the satellite lead by less than one slot.
                const auto slot = VdesSlotClock().slotAt(packet->getTag<SignalTimeInd>()->getStartTime());
                for (int first : ascStarts) {
                    if (slot % 2250 < first || slot % 2250 >= first + 90)
                        continue;
                    const auto window = slot - slot % 2250 + first;
                    if (window != measuredAsc) {
                        measuredAsc = window;
                        qualitySum = qualitySamples = 0;
                    }
                    const auto ratio = packet->getTag<SnirInd>()->getAverageSnir();
                    const auto decibels = 10 * std::log10(ratio * 50000. / 4200);
                    qualitySum += std::clamp(int(std::floor(40.5 + 4 * decibels)), 0, 255);
                    ++qualitySamples;
                }
            }
            if (scenario == "paging" && packet->isName("Simplified terminal")) {
                requireBulletin(!packet->hasBitError() && packet->peekDataAsBytes()->getBytes() == simplifiedReply(),
                    "Damaged simplified response at satellite");
                ++simplifiedRepliesReceived;
            }
            if (scenario == "training" && !packet->hasBitError()) {
                const auto block = packet->peekDataAsBytes()->getBytes();
                const int second = simTime().inUnit(SIMTIME_S);
                requireBulletin(trainingBlocks.count(block) && trainingSources.at(second).count(trainingBlocks.at(block)),
                    "Received a training block from the wrong transmitter");
                requireBulletin(decodedTraining[second].insert(trainingBlocks.at(block)).second, "Duplicate training block");
            }
            if (packet->isName("Scripted TER shared-band burst") && !packet->hasBitError()) {
                const auto frame = dynamicPtrCast<const VdeTerAcknowledgment>(decodeVdeTerFrame(*packet));
                requireBulletin(frame && frame->getSourceId() == 244000005 && frame->getDestinationId() == 244001009,
                    "Unexpected terrestrial acknowledgment at the monitor");
                receivedTer.push_back(simTime());
            }
            return;
        }
        Enter_Method_Silent();
        const auto tx = check_and_cast<const ITransmission *>(value);
        const auto packet = tx->getPacket();
        const auto protocol = packet->findTag<PacketProtocolTag>();
        if (protocol && protocol->getProtocol() == &ter::vdeTerProtocol) {
            if (scenario == "sharedInterference") {
                const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                requireBulletin(analog->getBandwidth() == Hz(100000) &&
                    analog->getPower() == terrestrialPower() && analog->getCenterFrequency() == Hz(variant == 1 ? 161637500 : 161837500), "Wrong interfering band");
            }
            if (scenario == "uncoordinated") {
                const auto data = dynamicPtrCast<const VdeTerShortData>(decodeVdeTerFrame(*packet));
                const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                const auto slot = VdesSlotClock().slotAt(tx->getStartTime());
                const int profile = uncoordinatedProfile();
                constexpr double terrestrialWatts[] = {8e-6, 16e-6, 8e-4, 4e-6, 3e-6, 2e-6};
                requireBulletin(data && data->getSourceId() == 244001002 && data->getDestinationId() == 244001003 &&
                    data->getPayloadArraySize() == 17 && band->getCenterFrequency() == Hz(161837500) && band->getBandwidth() == Hz(100000) &&
                    profile >= 0 && profile < int(std::size(terrestrialWatts)) && band->getPower() == W(terrestrialWatts[profile]) &&
                    std::abs(arrival->getStartPosition().distance(tx->getStartPosition()) - (profile == 2 ? 10000 : 1000)) < 1e-6 &&
                    tx->getStartTime() == slotStart(slot) && tx->getEndTime() <= slotStart(slot + 1), "Invalid default-map short data");
                for (int j = 1; j < 17; ++j)
                    requireBulletin(data->getPayload(j) == data->getPayload(0), "Terrestrial payload changed on air");
                std::cout << "V55 " << variant << " tx " << int(data->getPayload(0)) << " " << slot << " "
                          << arrival->getStartTime() << " " << arrival->getEndTime() << "\n";
            }
            if (scenario == "liveGrant" || scenario == "sharedOutside" || scenario == "lowerGrant") {
                const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                for (const auto& frame : decodeVdeTerFrames(*packet)) {
                    if (scenario == "sharedOutside") {
                        // Figure 28. TDMA channel 0, upper RAC positions 9 and 7.
                        const auto data = dynamicPtrCast<const VdeTerShortData>(frame);
                        const int slot = defaultMessages == 0 ? 31 * 90 + 6 * 9 : 47 * 90 + 6 * 7;
                        requireBulletin(data && data->getSourceId() == (defaultMessages == 0 ? shipId : 244001002) &&
                            data->getDestinationId() == 244001003 && tx->getStartTime() == slotStart(slot) &&
                            tx->getEndTime() <= slotStart(slot + 1) && band->getCenterFrequency() == Hz(161837500) &&
                            band->getBandwidth() == Hz(100000), "Unexpected default upper RAC transmission");
                        ++defaultMessages;
                    }
                    else if (const auto grant = dynamicPtrCast<const VdeTerResourceAllocation>(frame)) {
                        const bool lower = scenario == "lowerGrant";
                        const int asc = lower ? 44 * 90 + 6 * 9 : (lateShoreGrant() ? 51 : 40) * 90 + 6 * 10;
                        requireBulletin(grant->getSourceId() == 244000001 && grant->getDestinationId() == (lower ? 244001002 : 244001003) &&
                            grant->getTransmitChannel() == (lower ? 7 : 15) && grant->getReceiveChannel() == (lower ? 8 : 3) &&
                            grant->getLinkId() == 17 && grant->getFrameDelay() == (lower ? 3 : variant <= 53 ? 12 : 1) &&
                            tx->getStartTime() == slotStart(asc) && band->getCenterFrequency() == Hz(lower ? 157237500 : 161837500),
                            "Incorrect live shore grant");
                        ++shoreGrants;
                    }
                    else if (const auto data = dynamicPtrCast<const VdeTerDataFragment>(frame)) {
                        const bool lower = scenario == "lowerGrant";
                        const int first = lower ? 47 * 90 + 2 : (variant == 54 ? 41 : 52) * 90 + 1;
                        const int slot = first + 6 * shoreFragments;
                        requireBulletin(shoreGrants == 1 && data->getSourceId() == (lower ? 244001002 : 244000001) &&
                            data->getDestinationId() == (lower ? 244000001 : 244001003) &&
                            data->getMessageType() == (shoreFragments == 0 ? 74 : shoreFragments == 6 ? 76 : 75) &&
                            band->getCenterFrequency() == Hz(lower ? 157237500 : 161837500) && band->getBandwidth() == Hz(100000) &&
                            tx->getStartTime() == slotStart(slot) && tx->getEndTime() <= slotStart(slot + 1),
                            "Terrestrial data did not occupy the assigned lane");
                        sharedTerFragments.emplace_back(tx->getEndTime(), packet->peekDataAsBytes()->getBytes());
                        ++shoreFragments;
                    }
                }
            }
            if (scenario == "operational") {
                const auto frame = decodeVdeTerFrame(*packet);
                if (frame && frame->getMessageType() >= 20 && frame->getMessageType() <= 22) {
                    const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                    // Four BBSC opportunities beginning at position 2 of
                    // TDMA channel 0, repeated every minute in this setup.
                    constexpr int types[] = {20, 21, 21, 22};
                    const auto bytes = packet->peekDataAsBytes()->getBytes();
                    const auto slot = bulletinSlot(terrestrialBulletins);
                    requireBulletin(band->getCenterFrequency() == Hz(usesUpperBulletin() ? 161800000 : 157200000) && band->getBandwidth() == Hz(25000) &&
                        bytes.at(0) == 11 && bytes.at(1) == types[terrestrialBulletins % 4] && frame->getSourceId() == 244000001 &&
                        tx->getStartTime() == slotStart(slot) && tx->getEndTime() <= slotStart(slot + 1),
                        "Wrong terrestrial bulletin fragment, band or slot");
                    ++terrestrialBulletins;
                }
                const auto data = dynamicPtrCast<const VdeTerShortData>(frame);
                if (data) {
                    const auto analog = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
                    const bool stronger = variant == 18 || variant == 24 || variant == 30 || (variant >= 33 && variant <= 36);
                    const double watts = variant == 19 || variant == 25 || (variant >= 47 && variant <= 49) ? 12.5 :
                        variant >= 45 ? 1.6e-3 : variant >= 37 ? 8e-4 : stronger ? 16e-6 : 8e-6;
                    requireBulletin(terEnd == SIMTIME_ZERO && data->getSourceId() == 244001002 &&
                        data->getDestinationId() == 244001003 && data->getPayloadArraySize() == 17 &&
                        analog->getPower() == W(watts) && analog->getCenterFrequency() == Hz(161837500) &&
                        analog->getBandwidth() == Hz(100000), "Wrong terrestrial short-data burst");
                    for (int i = 0; i < 17; i++)
                        requireBulletin(data->getPayload(i) == 0x5a, "Wrong terrestrial byte on air");
                    const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                    terArrival = arrival->getStartTime();
                    terEnd = arrival->getEndTime();
                    requireBulletin(std::abs(arrival->getStartPosition().distance(tx->getStartPosition()) - (variant >= 37 ? 10000 : 1000)) < 1e-6 &&
                        // Figure 28 upper RAC, TDMA 0 positions 13 and 9.
                        tx->getStartTime() == slotStart(variant == 20 || variant == 26 ? 5094 : 4758),
                        "Terrestrial range or access slot changed");
                }
            }
            terrestrial.push_back(tx->getStartTime());
        }
        if (!protocol || protocol->getProtocol() != &vdeSatProtocol)
            return;
        const auto band = check_and_cast<const ScalarTransmissionAnalogModel *>(tx->getAnalogModel());
        if (scenario == "operational" && hasOperationalShore()) {
            const double frequency = usesUpperBulletin() ? 161800000 : 157200000;
            if (std::abs(band->getCenterFrequency().get() - frequency) < 12500 + band->getBandwidth().get() / 2) {
                requireBulletin(usesUpperBulletin(), "Satellite burst entered the lower terrestrial bulletin band");
                const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                for (int i = 0; i < 16; ++i) {
                    const auto slot = bulletinSlot(i);
                    requireBulletin(tx->getStartTime() >= slotStart(slot + 1) || arrival->getEndTime() <= slotStart(slot),
                        "Satellite RF entered a reserved terrestrial bulletin slot");
                }
            }
        }
        const auto scripted = std::string(packet->getName()) == "Scripted satellite fixture burst";
        const auto downlinkMode = packet->getDataLength() == B(2640) ? 28 : packet->getDataLength() == B(597) ? 25 : 32;
        const auto uplinkMode = packet->getDataLength() == B(92) ? 21 : 20;
        if (const auto downlink = decodeVdeSatFrame(downlinkMode, *packet)) {
            requireBulletin(band->getCenterFrequency() == Hz(downlinkMode == 28 ? 161837500 : 161912500) &&
                band->getBandwidth() == Hz(downlinkMode == 28 ? 100000 : 50000), "Satellite downlink used the wrong signaling band");
            if (scenario == "training" && variant >= 3) {
                const int second = tx->getStartTime().inUnit(SIMTIME_S);
                const auto bytes = packet->peekDataAsBytes()->getBytes();
                if (second == 3 || second >= 6)
                    requireBulletin(trainingBlocks.at(bytes) == tx->getTransmitterRadioId(), "Changed training source or block");
                else
                    requireBulletin(trainingBlocks.emplace(bytes, tx->getTransmitterRadioId()).second, "Repeated isolated training block");
                const int order = trainingSources[second].size();
                const int spacing = variant == 3 && second >= 7 ? 100 : variant == 4 && second == 6 ? 1 : 0;
                if (spacing == 1) {
                    constexpr int controls[] = {1, 2, 4, 5};
                    requireBulletin(order < 4 && trainingSources.at(controls[order]).count(tx->getTransmitterRadioId()),
                        "Wrong radio at staggered training offset");
                }
                if (spacing == 100) {
                    constexpr int controls[] = {1, 2, 4, 5};
                    requireBulletin(trainingSources.at(controls[(second - 7 + order) % 4]).count(tx->getTransmitterRadioId()),
                        "Unexpected order of the four overlapping radios");
                }
                requireBulletin(tx->getStartTime() == SimTime(second) +
                    SimTime(order * spacing, SIMTIME_MS) && downlinkMode == 32 &&
                    trainingSources[second].insert(tx->getTransmitterRadioId()).second, "Unexpected training transmitter");
            }
            if ((scenario == "operational" || scenario == "shared" || scenario == "liveGrant") && downlink->getMessageType() <= 6) {
                // Tables 67–68. Read the actual broadcast bytes independently
                // of the SBB decoder and the active channel map.
                const auto bytes = packet->peekDataAsBytes()->getBytes();
                const int part = satelliteBulletinParts % 6 + 1;
                const int first = (satelliteBulletinParts / 6 + 1) * 2250;
                requireBulletin(downlinkMode == 32 && bytes.size() == 39 && bytes[0] == part &&
                    tx->getStartTime() == slotStart(first + (part - 1) * 15) - SimTime(2, SIMTIME_MS),
                    "Wrong satellite bulletin order or time");
                if (part >= 2 && part <= 4) {
                    constexpr int down[] = {2226, 1226, 2284, 1284, 2225, 1225};
                    constexpr int up[] = {1226, 2226, 1225, 2225, 1224, 2224};
                    constexpr int lengths[] = {6, 6, 2, 6, 6, 6, 6, 2, 2, 12, 0, 0};
                    constexpr int functions[] = {0, 1, 4, 4, 4, 4, 4, 4, 2, 3, 5, 5};
                    for (int j = 0; j < 2; ++j) {
                        const int pair = 2 * (part - 2) + j;
                        const auto fields = bytes.data() + 1 + 17 * j;
                        requireBulletin(256 * fields[0] + fields[1] == down[pair] &&
                            256 * fields[2] + fields[3] == up[pair] && fields[4] == 0x11 + 16 * (part - 2),
                            "Wrong announced channel pair or bandwidth");
                        for (int i = 0; i < 12; ++i) {
                            const int shift = i % 2 ? 0 : 4;
                            requireBulletin(((fields[5 + i / 2] >> shift) & 15) == lengths[i] &&
                                ((fields[11 + i / 2] >> shift) & 15) == (pair >= 2 && i < 2 ? 5 : functions[i]),
                                "Unexpected satellite slot length or function");
                        }
                    }
                }
                ++satelliteBulletinParts;
            }
            if (scenario == "version")
                requireBulletin(downlinkMode == 32, "BBSC or ASC used the wrong Link ID");
            if (!scripted && (scenario == "uplink" || scenario == "downlink" || scenario == "paging") &&
                (downlink->getMessageType() == 11 || downlink->getMessageType() == 14 || downlink->getMessageType() == 16 || downlink->getMessageType() == 34)) {
                // Figure 52 pair A: ASC starts at 90, 810 and 1530. Each
                // contains six fifteen-slot bursts. Lead is exactly 2 ms.
                const auto aligned = tx->getStartTime() + SimTime(2, SIMTIME_MS);
                const VdesSlotClock clock;
                const auto slot = clock.slotAt(aligned);
                const int minuteSlot = slot % 2250;
                const auto asc = std::any_of(std::begin(ascStarts), std::end(ascStarts), [minuteSlot](int first) {
                    return minuteSlot >= first && minuteSlot < first + 90 && (minuteSlot - first) % 15 == 0;
                });
                requireBulletin(clock.atSlot(slot) == aligned && asc && downlinkMode == 32, "Unassigned downlink or signaling missed ASC");
                if (downlink->getMessageType() == 11) {
                    const auto bytes = packet->peekDataAsBytes()->getBytes();
                    const std::vector<uint8_t> header{11, 0, 32, 0x0e, 0x8b, 0x28, 0xe9};
                    requireBulletin(bytes.size() == 39 && std::equal(header.begin(), header.end(), bytes.begin()) &&
                        std::all_of(bytes.begin() + 7, bytes.begin() + 35, [](uint8_t b) { return b == 0; }), "Paging query targeted the wrong terminal");
                    queryAsc = slot - minuteSlot + 90 + 720 * ((minuteSlot - 90) / 720);
                    lastQueryEnd = tx->getEndTime();
                    pagingQueriesChecked++;
                    if (scriptedPaging())
                        pageSimplifiedTerminal(*tx);
                }
            }
            if (scenario == "uplink" && downlink->getMessageType() == 34) {
                const auto radio = getParentModule()->getSubmodule("vessel")->getSubmodule("satRadio");
                const auto receiver = check_and_cast<const IRadio *>(radio->getSubmodule("receiver"));
                shortReplyEnds.push_back(medium->getArrival(receiver, tx)->getEndTime());
            }
            if (scenario == "uncoordinated" && downlink->getMessageType() >= 30 && downlink->getMessageType() <= 32) {
                const int policy = uncoordinatedPolicy();
                const bool exclusive = policy == 5 || policy == 6 || policy == 7;
                requireBulletin(policy != 0 && downlinkMode == (exclusive ? 25 : 28) &&
                    band->getPower() == W(uncoordinatedWatts[policy]), "Unexpected satellite policy");
                if (downlinkMode == 28)
                    checkDownlinkFlux(*tx);
                const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                std::cout << "V55 " << variant << " sat " << int(downlink->getMessageType()) << " "
                          << tx->getStartTime() << " " << arrival->getStartTime() << " " << arrival->getEndTime() << "\n";
            }
            if (scenario == "liveGrant") {
                if (downlink->getMessageType() == 30)
                    requireBulletin(downlinkMode == (variant == 53 ? 25 : 28) && band->getPower() == W(12.5),
                        "Unexpected live-grant data mode or power");
                if (downlinkMode == 28) {
                    checkDownlinkFlux(*tx);
                    const int start = (variant == 54 ? 41 : 52) * 90;
                    const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                    requireBulletin(arrival->getEndTime() <= slotStart(start) || tx->getStartTime() >= slotStart(start + 270),
                        "Shared downlink crossed a live terrestrial grant");
                }
            }
            if (scenario == "operational" && downlink->getMessageType() == 30) {
                const bool exclusive = expectsExclusiveDownlink();
                requireBulletin(satEnd == SIMTIME_ZERO && downlinkMode == (exclusive ? 25 : 28),
                    "Unexpected downlink mode or repeated satellite data");
                if (exclusive)
                    requireBulletin(band->getPower() == W(12.5), "Exclusive control changed satellite power");
                else
                    checkDownlinkFlux(*tx);
                const auto arrival = medium->getArrival(terrestrialReceiver(), tx);
                satArrival = arrival->getStartTime();
                satEnd = arrival->getEndTime();
            }
            if (downlinkMode == 28) {
                requireBulletin(tx->getEndTime() - tx->getStartTime() == SimTime(2392, SIMTIME_MS), "Mode 28 RF duration differed");
                sharedData.push_back(tx->getStartTime());
                if (scenario == "sharedInterference") {
                    checkDownlinkFlux(*tx);
                    sharedFrames.push_back(packet->peekDataAsBytes()->getBytes());
                }
            }
            if (scripted && scenario == "reassign" && downlink->getMessageType() == 12) {
                const auto grant = staticPtrCast<const VdeSatAllocation>(downlink);
                const auto initial = std::find_if(downlinks.begin(), downlinks.end(), [](const auto& t) { return t.type == 12; });
                requireBulletin(initial != downlinks.end(), "Missing original allocation");
                const auto session = staticPtrCast<const VdeSatAllocation>(initial->message)->getSessions(0);
                requireBulletin((grant->getSessions(0) != session) == (variant == 1) &&
                    tx->getStartTime() == slotStart(3795) - SimTime(2, SIMTIME_MS) &&
                    grant->getShips(0) == (variant == 1 ? shipId : shipId + 1) &&
                    grant->getChannels(0) == (variant == 2 ? 6 : 7), "Wrong reassignment on air");
                ++scriptedRenewals;
            }
            if (scripted && scenario == "rollover" && downlink->getMessageType() == 13) {
                // Check the replacement on the wire, independently of the sender's timeout.
                ++scriptedRenewals;
                const auto bytes = packet->peekDataAsBytes()->getBytes();
                requireBulletin(count(downlinks, 13) == 1 && bytes.size() == 39 && bytes[7] == rolloverRenewal(),
                    "Wrong scripted uplink renewal");
                const auto original = encodeVdeSatFrame(32, downlinks.back().message)->getBytes();
                for (int i = 0; i < 35; ++i)
                    if (i != 7 && bytes[i] != original.at(i))
                        throw cRuntimeError("Scripted renewal changed ACK byte %d", i);
            }
            if (!scripted || !satApp) {
                downlinks.push_back({tx->getStartTime(), downlink->getMessageType(), downlink});
                if (scenario == "rollover" && downlink->getMessageType() == 13)
                    verifyRolloverAck(*packet, *staticPtrCast<const VdeSatUplinkAck>(downlink));
                if (satApp)
                    intercept(*tx, downlink, false);
            }
        }
        else {
            const auto shared = band->getCenterFrequency() == Hz(157262500);
            requireBulletin((shared || band->getCenterFrequency() == Hz(157312500)) && band->getBandwidth() == Hz(50000),
                "Satellite uplink used the wrong signaling band");
            if (scenario == "downlink") {
                const auto reply = decodeVdeSatFrame(uplinkMode, *packet);
                requireBulletin(reply && reply->getMessageType() == 36, "Unexpected short downlink response");
                shortReplyEnds.push_back(medium->getArrival(satelliteReceiver, tx)->getEndTime());
            }
            if (!scripted && shipApp) {
                const auto decoded = decodeVdeSatFrame(uplinkMode, *packet);
                requireBulletin(decoded != nullptr, "Invalid VDE-SAT mode-20 frame was transmitted");
                uplinks.push_back({tx->getStartTime(), decoded->getMessageType(), decoded});
                if ((scenario == "uplink" || scenario == "downlink" || scenario == "paging" || scenario == "version") &&
                    (decoded->getMessageType() == 21 || decoded->getMessageType() == 23 || decoded->getMessageType() == 33 || decoded->getMessageType() == 36)) {
                    if (scenario == "version" && decoded->getMessageType() == 23 && tx->getStartTime() < SimTime(150))
                        requireBulletin(uplinkMode == 20, "Default short-data Link ID changed");
                    const VdesSlotClock clock;
                    const auto slot = clock.slotAt(tx->getStartTime());
                    const int minuteSlot = slot % 2250;
                    const auto rac = std::any_of(std::begin(racStarts), std::end(racStarts), [minuteSlot](int first) {
                        return minuteSlot >= first && minuteSlot + 5 <= first + 179 && (minuteSlot - first) % 5 == 0;
                    });
                    requireBulletin(clock.atSlot(slot) == tx->getStartTime() && rac &&
                        (uplinkMode == 20 || (scenario == "version" && variant >= 3 && decoded->getMessageType() == 23 && uplinkMode == 21)),
                        "Unassigned uplink or response missed RAC or crossed its final guard");
                    if (decoded->getMessageType() == 21) {
                        if (scenario == "paging") {
                            const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx->getTransmitterRadioId()));
                            const auto port = scriptedPaging() ? getParentModule()->getSubmodule("uplink") :
                                getParentModule()->getSubmodule("vessel")->getSubmodule("satRadio");
                            requireBulletin(radio && radio->getParentModule() == port &&
                                pagingQueriesChecked == pagingResponsesChecked + 1 &&
                                tx->getStartTime() >= lastQueryEnd + SimTime(600000. / 299792458),
                                "Response from a non-target radio or before the paging query arrived");
                        }
                        const auto bytes = packet->peekDataAsBytes()->getBytes();
                        const std::vector<uint8_t> header{21, 0x0e, 0x8b, 0x28, 0xe9, 0x20};
                        if (scenario == "paging" && variant >= 5) {
                            const bool measured = variant == 8 ? pagingQuality->observations == 3 && queryAsc == 3060 :
                                qualitySamples && measuredAsc == queryAsc;
                            requireBulletin(measured && bytes.size() == 12 && band->getPower() == W(5),
                                "Missing ASC measurement or wrong paging response power");
                            auto expected = header;
                            expected[5] = variant == 5 ? 0x20 : 0x21;
                            expected.push_back(variant == 8 ? 60 : (qualitySum + qualitySamples / 2) / qualitySamples);
                            expected.resize(10, 0x23);
                            uint16_t crc = 0;
                            for (auto byte : expected) {
                                crc ^= uint16_t(byte) << 8;
                                for (int bit = 0; bit < 8; ++bit)
                                    crc = (crc << 1) ^ (crc & 0x8000 ? 0x8005 : 0);
                            }
                            expected.push_back(crc >> 8);
                            expected.push_back(crc & 255);
                            if (bytes != expected || !expected[6] || expected[6] == 255)
                                throw cRuntimeError("Paging CQI %u, expected %u from %u bursts", bytes[6], expected[6], qualitySamples);
                            EV_INFO << "Measured paging CQI " << int(bytes[6]) << "\n";
                        }
                        else if (scriptedPaging()) {
                            requireBulletin(bytes == simplifiedReply() && band->getPower() == W(5),
                                "Simplified terminal sent the wrong capability, identity or power");
                        }
                        else
                            requireBulletin(bytes.size() == 12 && std::equal(header.begin(), header.end(), bytes.begin()),
                                "Paging reply did not identify the queried M.2092-2 terminal");
                        pagingResponsesChecked++;
                    }
                }
                if (shared && scenario == "lowerGrant" && variant == 3) {
                    // LC 7/8 occupies TDMA lane 2 for three frames, including slot 4262.
                    for (int slot = 47 * 90 + 2; slot < 50 * 90; slot += 6)
                        requireBulletin(tx->getEndTime() <= slotStart(slot) || tx->getStartTime() >= slotStart(slot + 1),
                            "Satellite RF entered the live lower-band assignment");
                }
                if (shared && scenario == "shared") {
                    // Renewed and initial grants both protect this complete interval.
                    const VdesSlotClock clock;
                    const bool overlap = tx->getStartTime() < clock.atSlot(5110) && tx->getEndTime() > clock.atSlot(5105);
                    if (overlap && variant >= 1 && variant <= 3)
                        throw cRuntimeError("Shared uplink overlapped the terrestrial grant");
                    // Test the whole RF interval including a burst starting
                    // in the previous lane and ending inside a protected one.
                    if (variant == 6 || variant == 7)
                        for (int slot = 47 * 90 + 2; slot < 48 * 90; slot += 6)
                            requireBulletin(tx->getEndTime() <= clock.atSlot(slot) || tx->getStartTime() >= clock.atSlot(slot + 1),
                                "Shared RF overlapped a protected terrestrial slot");
                }
                if (shared && uplinkMode == 21) {
                    const VdesSlotClock clock;
                    const auto first = clock.slotAt(tx->getStartTime());
                    requireBulletin(tx->getStartTime() == clock.atSlot(first) && tx->getEndTime() <= clock.atSlot(first + 1),
                        "Shared Link 21 burst did not fit one whole slot");
                    sharedData.push_back(tx->getStartTime());
                }
                if (shared && decoded->getMessageType() == 29) {
                    const auto satellite = getParentModule()->getSubmodule("satellite");
                    const auto receiver = check_and_cast<const IRadio *>(satellite->getSubmodule("satRadio")->getSubmodule("sharedReceiver"));
                    const auto arrival = medium->getArrival(receiver, tx);
                    const auto range = arrival->getStartPosition().distance(tx->getStartPosition());
                    requireBulletin(std::abs((arrival->getStartTime() - tx->getStartTime()).dbl() - range / 299792458) < 1e-10,
                        "Pair-C acknowledgment arrival did not follow one-way propagation");
                    if (scenario == "sharedInterference" || (scenario == "liveGrant" && variant == 60)) {
                        const auto ack = staticPtrCast<const VdeSatDownlinkAck>(decoded);
                        const auto bytes = packet->peekDataAsBytes()->getBytes();
                        // In 60 the first shared burst was withheld. Only the next one arrived.
                        const uint8_t expected = (variant == 0 || variant == 60) && sharedAcks.empty() ? 0xff : 0xfe;
                        requireBulletin(ack->getShipId() == shipId && ack->getSatelliteId() == 1 && bytes.size() == 12 &&
                            bytes[9] == expected && ack->getLoss(2) == expected, "Incorrect shared-band ACK endpoint or current loss mask");
                    }
                    sharedAcks.push_back(tx->getStartTime());
                }
                intercept(*tx, decoded, true);
            }
            if (scenario == "guard") {
                const VdesSlotClock clock;
                const auto start = clock.slotAt(tx->getStartTime());
                const auto arrival = medium->getArrival(satelliteReceiver, tx);
                const int sequence = guardSequences.at(observedGuards);
                const int end = 810 + 720 * (sequence / 2 % 3) + 2250 * (sequence / 6);
                const bool legal = sequence % 2 == 0;
                const auto& map = vessel->getSlotMap();
                const auto range = getParentModule()->par("altitude").doubleValueInUnit("m");
                // Table 9, Link 20. Compare the actual arrival end with the
                // next downlink lead independently of the board outcome.
                const bool clearsLead = 263.0 / 2100 + range / 299792458 + 0.002 <= (legal ? 10 : 5) * 60.0 / 2250;
                requireBulletin(start == end - (legal ? 10 : 5) && tx->getEndTime() - tx->getStartTime() == SimTime(263) / 2100 &&
                    std::abs((arrival->getStartTime() - tx->getStartTime()).dbl() - range / 299792458) < 1e-10 &&
                    map.fits(start, 5, VdeSatSlotFunction::RAC) == legal && map.at(end - 1).function == VdeSatSlotFunction::GUARD &&
                    (arrival->getEndTime() <= clock.atSlot(end) - SimTime(2, SIMTIME_MS)) == clearsLead,
                    "RAC guard or slant-range arrival bound was incorrect");
                observedGuards++;
            }
        }
    }

    void verifyDownlinkMasks(const Packet& packet) const
    {
        // Table 80, octets 7–9 (zero-based). Each subframe has one burst.
        // List missing positions in time order, including a possible empty
        // fifth grant in case 5. Earlier positions age out after three ACKs.
        static const std::array<std::vector<int>, 8> missing{{
            {2}, {2}, {2}, {2, 4}, {2, 3}, {2, 3, 4, 5}, {2, 3, 4}, {2, 3}
        }};
        const int reply = count(uplinks, 29);
        const auto bytes = packet.peekDataAsBytes()->getBytes();
        const auto ack = staticPtrCast<const VdeSatDownlinkAck>(uplinks.back().message);
        requireBulletin(bytes.size() >= 10 && bytes[0] == 29 && bytes[1] == 1,
            "Unexpected downlink ACK header");
        for (int mask = 0; mask < 3; ++mask) {
            const int burst = reply - 2 + mask;
            if (burst < 1)
                continue;
            const auto& lost = missing.at(scenario == "downlinkHistory" ? variant : 0);
            const bool missed = scenario == "downlinkHistory" && std::find(lost.begin(), lost.end(), burst) != lost.end();
            const int expected = missed ? 0xff : 0xfe;
            if (bytes[7 + mask] != expected || ack->getLoss(mask) != expected)
                throw cRuntimeError("ACK %d mask %d for burst %d was %02x on wire, decoded %02x, expected %02x",
                    reply, mask, burst, bytes[7 + mask], int(ack->getLoss(mask)), expected);
        }
    }

    // Table 80. Lose burst 2, then vary how far its NACK must travel
    // through the three masks before the satellite receives a reply.
    void interceptDownlinkHistory(const ITransmission& tx, int type)
    {
        if (type >= 30 && type <= 32) {
            const int burst = count(downlinks, 30) + count(downlinks, 31) + count(downlinks, 32);
            if (burst == 2 || (variant == 3 && burst == 4) || (variant >= 4 && burst == 3) ||
                ((variant == 5 || variant == 6) && burst == 4))
                suppressReception(tx, "vessel");
        }
        else if (type == 29) {
            const int reply = count(uplinks, 29);
            if ((reply == 2 && ((variant >= 1 && variant <= 3) || variant == 7)) || (reply == 3 && (variant == 2 || variant == 3))) {
                suppressReception(tx, "satellite");
                ++lostControls;
            }
        }
    }

    // One fragment per subframe. Track Table 80 independently by
    // ship even when both replies occur in the same ACK interval.
    void observeConcurrentDownlinks(const ITransmission& tx, int type)
    {
        if (type != 12 && (type < 29 || type > 32))
            return;
        // Figure 52, pair A, seed 0. The second ship joins one
        // subframe later and uses LC 4 alongside the first ship's LC 3.
        constexpr std::array<int, 8> asc{3060, 3780, 4590, 5310, 6030, 6840, 7560, 8280};
        const auto lead = SimTime(2, SIMTIME_MS);
        const auto bytes = tx.getPacket()->peekDataAsBytes()->getBytes();
        const int address = type == 12 ? 3 : type == 29 ? 2 : 9;
        requireBulletin(bytes.size() >= (type == 29 ? 12 : 15) && bytes[0] == type &&
            bytes[address] == 14 && bytes[address + 1] == 139 && bytes[address + 2] == 40 &&
            (bytes[address + 3] == 233 || bytes[address + 3] == 234), "Unexpected downlink endpoint");
        const int peer = bytes[address + 3] - 233;
        auto& history = histories[peer];
        const auto sent = int(history.masks.size());
        requireBulletin(history.replies < 7, "Extra transmission after final ACK");
        const auto start = asc.at(history.replies + peer);
        if (type == 12) {
            if (!sent)
                history.session = bytes[9];
            // The last subframe has only one grant. Its first ASC
            // opportunity is free even when LC 4 remains assigned.
            const int position = peer && sent < 6 ? 1 : 0;
            history.channel = bytes[7];
            requireBulletin(history.grants == sent && history.replies == sent &&
                tx.getStartTime() == slotStart(start + 15 * position) - lead &&
                (history.channel == 3 + peer || (peer && sent == 6 && history.channel == 3)) &&
                bytes[8] == 25 && history.session && bytes[9] == history.session,
                "Unexpected concurrent downlink grant, session or channel");
            ++history.grants;
            return;
        }
        if (type == 29) {
            const auto radio = dynamic_cast<const cModule *>(medium->getRadio(tx.getTransmitterRadioId()));
            const auto node = peer ? getParentModule()->getSubmodule("extra", 0) : getParentModule()->getSubmodule("vessel");
            requireBulletin(radio && radio->getParentModule() == node->getSubmodule("satRadio") &&
                tx.getStartTime() == slotStart(start + 515 + 5 * (history.channel - 3)) &&
                bytes.size() == 12 && bytes[1] == 1 && history.replies + 1 == sent, "Unexpected ACK source or order");
            for (int age = 0; age < 3; ++age)
                requireBulletin(bytes[9 - age] == (age < sent ? history.masks[sent - 1 - age] : 0xff),
                    "A downlink ACK mixed or shifted the two ships' loss histories");
            ++history.replies;
            return;
        }
        const int loss = peer == variant - 8 ? 1 : 3;
        const int index = sent > loss ? sent - 1 : sent;
        requireBulletin(history.grants == sent + 1 && tx.getStartTime() == slotStart(start + 120 + 90 * (history.channel - 3)) - lead &&
            history.replies == sent && type == (index == 0 ? 30 : index == 5 ? 32 : 31) &&
            bytes[13] == 0 && bytes[14] == (index ? index : 5), "Unexpected fragment or retry order");
        requireBulletin(history.session && bytes[8] == history.session && histories[1 - peer].session != history.session,
            "Downlink session changed or was shared");
        if (sent == loss) {
            history.dropped = bytes;
            suppressReception(tx, peer ? "extra" : "vessel", peer ? 0 : -1);
        }
        if (sent == loss + 1)
            requireBulletin(bytes == history.dropped, "Retry changed the missing fragment");
        history.masks.push_back(sent == loss ? 0xff : 0xfe);
    }

    void verifyConcurrentDownlinks() const
    {
        expectResults(*satApp, {VDE_SUCCESS, VDE_SUCCESS});
        requireBulletin(std::get<0>(satApp->results[0]) != std::get<0>(satApp->results[1]) &&
            histories[0].replies == 7 && histories[1].replies == 7, "Missing distinct completions or ACKs");
        expectSegment(*shipApp, 1, shipId, 3000);
        const auto peer = check_and_cast<VdeSatSocketProbe *>(getParentModule()->getSubmodule("extra", 0)->getSubmodule("satApp"));
        requireBulletin(peer->segments.size() == 1, "Second downlink did not deliver exactly once");
        expectSegmentBytes(peer->segments.front(), 1, shipId + 1, 3000, 73);
    }

    void verifyDownlinkHistory() const
    {
        // Original fragment ordinals, including retries. In case 5 the
        // satellite can grant one empty subframe when the retries run out.
        const std::array<std::vector<int>, 8> sequences{{
            {0, 1, 1, 2, 3, 4, 5},
            {0, 1, 2, 1, 3, 4, 5},
            {0, 1, 2, 3, 1, 4, 5},
            {0, 1, 2, 3, 1, 3, 4, 5},
            {0, 1, 1, 1, 2, 3, 4, 5},
            {0, 1, 1, 1},
            {0, 1, 1, 1, 1, 2, 3, 4, 5},
            {0, 1, 2, 1, 2, 3, 4, 5},
        }};
        const auto& expected = sequences.at(variant);
        const bool exhausted = variant == 5;
        constexpr std::array<int, 8> lostReplies{0, 1, 2, 2, 0, 0, 0, 1};
        requireBulletin(lostControls == lostReplies.at(variant), "Wrong number of suppressed history replies");
        verifyDownlinkBursts(expected, exhausted);
        expectResults(*satApp, {exhausted ? VDE_NO_ACK : VDE_SUCCESS});
        if (exhausted)
            requireBulletin(shipApp->segments.empty(), "Incomplete downlink delivered after retry exhaustion");
        else
            expectSegment(*shipApp, 1, shipId, 3000);
    }

    // Figure 52, pair A, seed 0. LC 7 has 30 one-slot bursts and LC 6 has 90.
    static constexpr std::array<int, 5> uplinkAsc{3060, 3780, 4590, 5310, 6030};
    struct UplinkProfile {
        int channel;
        int offset;
        int capacity;
        int fragments;
        int lostIndex;
    };
    static constexpr std::array<UplinkProfile, 2> uplinkProfiles{{{7, 480, 30, 3, 1}, {6, 390, 90, 4, 2}}};
    std::array<int, 2> uplinkReplies{};
    std::array<int, 2> droppedFragments{};

    int uplinkRetries(int ship) const
    {
        if (variant == 5)
            return ship ? 2 : 3;
        constexpr std::array<int, 5> retries{0, 1, 2, 2, 3};
        return ship == 0 ? retries.at(variant) : variant == 0 ? 0 : 1;
    }

    UplinkProfile historyProfile(int ship) const
    {
        // After three LC 6 subframes only original positions 70..89 remain
        // in the 200-bit history. Lose one of the retained positions.
        if (variant == 5 && ship == 1)
            return {6, 390, 90, 80, 72};
        return uplinkProfiles[ship];
    }

    void setupUplinkHistory()
    {
        auto peer = check_and_cast<VdeSatSocketProbe *>(getParentModule()->getSubmodule("extra", 0)->getSubmodule("satApp"));
        at(slotStart(2880) - SimTime(1, SIMTIME_MS), [this] { shipApp->submitSegment(7, 170); });
        at(slotStart(2885) - SimTime(1, SIMTIME_MS), [this, peer] { peer->submitSegment(7, variant == 5 ? 5800 : 240, 73); });
        at(SimTime(235), [this, peer] {
            verifyUplinkHistory();
            expectResults(*shipApp, {variant == 3 ? VDE_NO_ACK : VDE_SUCCESS});
            expectResults(*peer, {VDE_SUCCESS});
            requireBulletin(satApp->segments.size() == (variant == 3 ? 1 : 2), "Wrong uplink delivery count");
            for (int ship = variant == 3 ? 1 : 0; ship < 2; ++ship) {
                const auto delivery = std::find_if(satApp->segments.begin(), satApp->segments.end(),
                    [ship](const auto& segment) { return std::get<0>(segment) == shipId + ship; });
                requireBulletin(delivery != satApp->segments.end(), "Missing uplink delivery");
                expectSegmentBytes(*delivery, shipId + ship, 7, ship ? (variant == 5 ? 5800 : 240) : 170, ship ? 73 : 0);
            }
            EV_INFO << "Uplink ACK history passed\n";
        });
    }

    int uplinkSession(int ship) const
    {
        for (const auto& tx : downlinks)
            if (tx.type == 12) {
                const auto grant = staticPtrCast<const VdeSatAllocation>(tx.message);
                if (grant->getShips(0) == shipId + ship) {
                    requireBulletin(grant->getSessions(0) && grant->getLinkIds(0) == 21 &&
                        grant->getChannels(0) == uplinkProfiles[ship].channel && grant->getChannels(1) == 255 &&
                        tx.start == slotStart(uplinkAsc[0] + ship * 15) - SimTime(2, SIMTIME_MS),
                        "Unexpected uplink grant");
                    return grant->getSessions(0);
                }
            }
        throw cRuntimeError("Missing grant for ship %u", shipId + ship);
    }

    void interceptUplinkHistory(const ITransmission& tx, const Ptr<const VdeSatMessage>& message)
    {
        if (message->getMessageType() == 31) {
            const auto frag = staticPtrCast<const VdeSatFragment>(message);
            const int ship = frag->getSourceId() == shipId ? 0 : 1;
            const int losses = ship ? uplinkRetries(ship) : std::min(variant, 3);
            if (frag->getIndex() == historyProfile(ship).lostIndex && droppedFragments[ship] < losses) {
                suppressReception(tx, "satellite");
                ++droppedFragments[ship];
            }
        }
        else if (message->getMessageType() == 13) {
            const auto bytes = tx.getPacket()->peekDataAsBytes()->getBytes();
            requireBulletin(bytes.size() == 39 && bytes[0] == 13 && bytes[1] == 1, "Invalid uplink ACK header");
            const uint32_t recipient = (uint32_t(bytes[2]) << 24) | (bytes[3] << 16) | (bytes[4] << 8) | bytes[5];
            requireBulletin(recipient == shipId || recipient == shipId + 1, "Unknown uplink ACK recipient");
            const int ship = recipient - shipId;
            const int frame = uplinkReplies[ship]++;
            const int retries = uplinkRetries(ship);
            requireBulletin(frame <= retries && bytes[6] == uplinkSession(ship) &&
                (bytes[7] != 0) == (frame < retries), "Wrong ACK session or resource renewal");
            const auto start = slotStart(uplinkAsc.at(frame + 1)) - SimTime(2, SIMTIME_MS);
            requireBulletin(tx.getStartTime() >= start && tx.getStartTime() < start + SimTime(2400, SIMTIME_MS),
                "Uplink ACK outside the following ASC");

            // Table 82, oldest position first. All unused and pre-grant bits
            // remain set. Each retry uses position zero of its new subframe.
            const auto profile = historyProfile(ship);
            const int capacity = profile.capacity;
            const int first = 200 - (frame + 1) * capacity;
            std::array<bool, 200> received{};
            for (int index = 0; index < profile.fragments; ++index)
                if (first + index >= 0 && (!retries || index != profile.lostIndex))
                    received.at(first + index) = true;
            if (retries && frame == retries && !(ship == 0 && variant == 3))
                received.at(200 - capacity) = true;
            for (int bit = 0; bit < 200; ++bit) {
                const bool missing = bytes[10 + bit / 8] & (0x80 >> (bit % 8));
                if (missing == received[bit])
                    throw cRuntimeError("Ship %u ACK %d has wrong mask bit %d", recipient, frame + 1, bit);
            }
        }
    }

    void verifyUplinkHistory() const
    {
        requireBulletin(count(uplinks, 20) == 2 && count(downlinks, 12) == 2, "Unexpected uplink access count");
        std::array<int, 2> sent{};
        std::array<Ptr<const VdeSatFragment>, 2> originals{};
        for (const auto& tx : uplinks) {
            if (tx.type == 20)
                continue;
            const auto frag = dynamicPtrCast<const VdeSatFragment>(tx.message);
            requireBulletin(frag && (frag->getSourceId() == shipId || frag->getSourceId() == shipId + 1),
                "Unexpected uplink sender or message");
            const int ship = frag->getSourceId() - shipId;
            const int ordinal = sent[ship]++;
            const auto profile = historyProfile(ship);
            const int last = profile.fragments - 1;
            const int frame = std::max(0, ordinal - last);
            const int index = frame ? profile.lostIndex : ordinal;
            const int offset = profile.offset + (frame ? 0 : ordinal);
            if (frame > uplinkRetries(ship) || tx.start != slotStart(uplinkAsc.at(frame) + offset) ||
                frag->getSessionId() != uplinkSession(ship) ||
                tx.type != (index == 0 ? 30 : index == last ? 32 : 31) || frag->getIndex() != (index ? index : last))
                throw cRuntimeError("Unexpected uplink burst %d for ship %u", ordinal + 1, shipId + ship);
            if (!frame && index == profile.lostIndex)
                originals[ship] = frag;
            if (frame) {
                const auto& original = originals[ship];
                requireBulletin(original && original->getPayloadArraySize() == 73 && frag->getPayloadArraySize() == 73,
                    "Expected a full Link ID 21 interior fragment");
                for (int i = 0; i < 73; ++i)
                    requireBulletin(frag->getPayload(i) == original->getPayload(i), "Retry changed uplink fragment bytes");
            }
        }
        for (int ship = 0; ship < 2; ++ship)
            requireBulletin(sent[ship] == historyProfile(ship).fragments + uplinkRetries(ship) &&
                uplinkReplies[ship] == 1 + uplinkRetries(ship), "Missing uplink burst or ACK");
    }

  public:
    virtual ~VdeSatBulletinProbe()
    {
        for (auto& pending : actions)
            cancelAndDelete(pending.first);
    }
};

Define_Module(VdeSatBulletinProbe);

} // namespace inet::vdes::test

#endif
