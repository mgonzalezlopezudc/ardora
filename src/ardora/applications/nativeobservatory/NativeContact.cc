// SPDX-License-Identifier: LGPL-3.0-or-later
#include <charconv>
#include <iomanip>
#include <memory>
#include <sstream>

#include "ardora/applications/observatoryfleet/Observation.h"
#include "ardora/applications/oceannavigation/Navigation.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet {

namespace {
using survey::Bytes;

Bytes parseRecord(const std::string& hex)
{
    Bytes result;
    for (size_t i = 0; i < hex.size(); i += 2) {
        uint8_t byte;
        auto start = hex.data() + i;
        if (hex.size() - i < 2 || std::from_chars(start, start + 2, byte, 16).ptr != start + 2)
            throw cRuntimeError("Invalid input hex");
        result.push_back(byte);
    }
    return result;
}

void trace(const char *event, int receiver, const Bytes& record)
{
    std::ostringstream hex;
    hex << std::hex << std::setfill('0');
    for (auto byte : record)
        hex << std::setw(2) << int(byte);
    EV_INFO << "CONTACT " << event << " " << receiver << " " << simTime().raw() << " " << hex.str() << endl;
}
} // namespace

class NativeContact : public cSimpleModule
{
    enum Action { RANGE, OFFER, OFFLOAD };
    int station = 0, vehicle = 0, side = 0, vehicles = 0;
    simtime_t period, phase, frameTime;
    survey::Ledger collected;
    std::map<int, navigation::Range> ranges;

    bool anchor(int index) const
    {
        return index == 0 || index == side - 1 || index == side * (side - 1);
    }

    void initialize() override
    {
        station = par("station");
        vehicle = par("vehicle");
        vehicles = par("vehicles");
        side = par("side");
        auto mac = getModuleByPath("^.wlan[0].mac");
        period = mac->par("period");
        phase = mac->par("phase");
        // GenericRadio rounds its 96-bit header and UWAN body separately.
        double bitrate = mac->par("bitrate");
        frameTime = SimTime(96 / bitrate) + SimTime((47 + mac->par("mtu").intValue()) * 8 / bitrate);
        if (station == 0)
            scheduleAt(3 * period - SimTime(100, SIMTIME_MS), new cMessage("close collection", OFFLOAD));
        else if (station >= 2) {
            if (anchor(station - 2) && !par("muteAnchor").boolValue())
                scheduleAt(period - 1, new cMessage("range", RANGE));
            scheduleAt(2 * period, new cMessage("sample", OFFER));
        }
    }

    void act(int action)
    {
        if (action == RANGE) {
            // The first service slot follows one full setup cycle. This
            // one-way ranging experiment assumes synchronized clocks.
            Bytes ping;
            survey::put(ping, (period + phase).inUnit(SIMTIME_NS), 8);
            send(new Packet("anchor departure", makeShared<BytesChunk>(ping)), "groupOut");
        }
        else if (action == OFFER) {
            uint32_t source = vehicle + (station - 2) * vehicles;
            survey::Reading reading{source, 1, 1, uint64_t(simTime().inUnit(SIMTIME_NS)), 15000};
            auto bytes = parseRecord(par("peerBytes").stdstringValue());
            if (bytes.empty())
                bytes = reading.encode();
            trace("offer", source, bytes);
            send(new Packet("instrument report", makeShared<BytesChunk>(bytes)), "payloadOut");
        }
        else {
            std::vector<navigation::Range> fixes;
            for (const auto& entry : ranges)
                fixes.push_back(entry.second);
            auto fix = navigation::solve(fixes, 7, .01);
            if (!fix.valid || navigation::norm(fix.sigma) > .25) {
                EV_INFO << "CONTACT hold " << vehicle << " " << fixes.size() << endl;
                return;
            }
            std::ostringstream position;
            position << std::setprecision(14) << fix.position.x << " " << fix.position.y << " " << fix.position.z;
            EV_INFO << "CONTACT fix " << vehicle << " " << position.str() << endl;
            std::vector<survey::Reading> readings;
            for (const auto& entry : collected.accepted)
                readings.push_back(survey::Reading::decode(entry.second));
            if (!readings.empty())
                send(new Packet("vehicle batch", makeShared<BytesChunk>(survey::batch(readings))), "groupOut");
        }
    }

    void observe(int source, const Bytes& body)
    {
        int index = (source - vehicle) / vehicles;
        if (body.size() != 8 || source != vehicle + vehicles * index || !anchor(index))
            return;
        auto departure = SimTime(survey::get(body, 0, 8), SIMTIME_NS);
        auto delay = simTime() - departure - frameTime;
        // Survey positions are local north/east/depth. INET uses east,
        // south, elevation. Only the scorer knows the true vehicle pose.
        double centre = (side - 1) * 2.5;
        navigation::Point point{centre - 5 * (index / side), 5 * (index % side) - centre, 10};
        ranges[source] = {point, delay.dbl() * 1500, .001};
        EV_INFO << "CONTACT range " << vehicle << " " << source << " " << departure.raw()
                << " " << simTime().raw() << endl;
    }

    void handleMessage(cMessage *msg) override
    {
        std::unique_ptr<cMessage> owner(msg);
        if (msg->isSelfMessage()) {
            act(msg->getKind());
            return;
        }
        auto bytes = check_and_cast<Packet *>(msg)->peekDataAsBytes()->getBytes();
        if (msg->arrivedOn("payloadIn")) {
            try {
                auto source = survey::Reading::decode(bytes).source;
                if (station != 0 || (source - 1) % vehicles != unsigned(vehicle - 1) ||
                        source > unsigned(side * side * vehicles) || collected.receive(bytes) != survey::Receipt::New)
                    throw cRuntimeError("Unexpected or repeated instrument identity");
                trace("collect", vehicle, bytes);
            }
            catch (const std::invalid_argument&) {
                trace("reject", vehicle, bytes);
            }
        }
        else {
            // Native group service supplies a four-byte network sender.
            auto source = survey::get(bytes, 0);
            Bytes body(bytes.begin() + 4, bytes.end());
            if (station == 0)
                observe(source, body);
            else if (station == 1 && source == 513)
                send(new Packet("gateway ingress", makeShared<BytesChunk>(body)), "uplink");
        }
    }
};

Define_Module(NativeContact);

class Landing : public cSimpleModule
{
    survey::Ledger received;

    void handleMessage(cMessage *msg) override
    {
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(msg));
        int gateway = par("gateway");
        for (auto& reading : survey::unpack(packet->peekDataAsBytes()->getBytes())) {
            auto bytes = reading.encode();
            if (received.receive(bytes) != survey::Receipt::New)
                throw cRuntimeError("Repeated reading at landing");
            trace(gateway ? "offload" : "deliver", gateway, bytes);
        }
        if (gateway)
            send(packet.release(), "out");
    }
};

Define_Module(Landing);

} // namespace inet
