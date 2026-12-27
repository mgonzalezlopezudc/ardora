// SPDX-License-Identifier: LGPL-3.0-or-later
#include <array>
#include <sstream>
#include <iomanip>
#include <cmath>
#include "inet/applications/udpapp/UdpBasicApp.h"
#include "inet/common/Simsignals.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/L3AddressTag_m.h"

namespace inet {

class NeighbourField : public UdpBasicApp
{
    struct Sample { simtime_t time = SIMTIME_ZERO; double x = 0; double value = 0; bool valid = false; };
    std::array<Sample, 3> samples;
    int id = 0;
    simtime_t maxAge;

    void score() {
        int count = 0;
        double sum = 0;
        for (const auto& sample : samples)
            if (sample.valid && sample.time <= simTime() && simTime() - sample.time < maxAge) {
                count++;
                sum += sample.value;
            }
        emit(registerSignal("coverage"), count);
        emit(registerSignal("sum"), sum);

        // Interpolate only inside the convex hull of fresh advertised positions.
        // Missing brackets produce no estimate: extrapolation is not a measurement.
        int reconstructed = 0;
        for (int target = 0; target < 2; target++) {
            double x = par(target == 0 ? "target0" : "target1").doubleValue();
            const Sample *left = nullptr, *right = nullptr;
            for (const auto& sample : samples) {
                if (!sample.valid || sample.time > simTime() || simTime() - sample.time >= maxAge)
                    continue;
                if (sample.x <= x && (!left || sample.x > left->x))
                    left = &sample;
                if (sample.x >= x && (!right || sample.x < right->x))
                    right = &sample;
            }
            bool valid = left && right && (left == right || left->x < right->x);
            emit(registerSignal(target == 0 ? "fieldValid0" : "fieldValid1"), static_cast<intval_t>(valid));
            if (valid) {
                double estimate = left == right ? left->value : left->value +
                    (right->value - left->value) * (x - left->x) / (right->x - left->x);
                emit(registerSignal(target == 0 ? "fieldEstimate0" : "fieldEstimate1"), estimate);
                reconstructed++;
            }
        }
        emit(registerSignal("fieldCoverage"), reconstructed);
    }

    virtual void initialize(int stage) override {
        UdpBasicApp::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            id = par("stationId");
            maxAge = par("maxAge");
            if (id < 0 || id >= 3 || maxAge <= SIMTIME_ZERO || !std::isfinite(par("reading").doubleValue()) ||
                !std::isfinite(par("target0").doubleValue()) || !std::isfinite(par("target1").doubleValue()))
                throw cRuntimeError("Invalid neighbour field configuration");
        }
    }

    virtual void sendPacket() override {
        auto mobility = check_and_cast<IMobility *>(getContainingNode(this)->getSubmodule("mobility"));
        samples[id] = {simTime(), mobility->getCurrentPosition().x, par("reading").doubleValue(), true};
        score();
        if (!par("exchange").boolValue())
            return;
        std::ostringstream wire;
        wire << std::setprecision(17);
        for (int i = 0; i < 3; i++)
            if (samples[i].valid && simTime() - samples[i].time < maxAge)
                wire << i << ' ' << samples[i].time.str() << ' ' << samples[i].x << ' ' << samples[i].value << '\n';
        auto text = wire.str();
        auto packet = new Packet("field-cache", makeShared<BytesChunk>(std::vector<uint8_t>(text.begin(), text.end())));
        emit(packetSentSignal, packet);
        socket.sendTo(packet, chooseDestAddr(), destPort);
        numSent++;
    }

    virtual void processPacket(Packet *packet) override {
        if (!packet->hasBitError() && packet->getDataLength() <= B(256)) {
            auto bytes = packet->peekDataAsBytes()->getBytes();
            std::istringstream wire(std::string(bytes.begin(), bytes.end()));
            int origin;
            double timestamp, x, value;
            while (wire >> origin >> timestamp >> x >> value) {
                if (origin < 0 || origin >= 3 || origin == id || !std::isfinite(timestamp) ||
                    !std::isfinite(x) || !std::isfinite(value) || timestamp < 0 || timestamp > simTime().dbl())
                    continue;
                simtime_t acquired = SimTime(timestamp);
                if (simTime() - acquired < maxAge && (!samples[origin].valid || acquired > samples[origin].time))
                    samples[origin] = {acquired, x, value, true};
            }
            score();
        }
        UdpBasicApp::processPacket(packet);
    }
};
Define_Module(NeighbourField);
}
