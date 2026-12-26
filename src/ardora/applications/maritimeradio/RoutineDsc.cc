// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <memory>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "ardora/applications/maritimeradio/RoutineDscCodec.h"

namespace inet::maritimeradio {

class RoutineDsc : public cSimpleModule
{
  private:
    cMessage *transmit = nullptr;
    cMessage *timeout = nullptr;
    int own = 0;
    int peer = 0;
    int channel = 0;
    bool caller = false;
    bool waiting = false;
    int attempts = 0;
    int replies = 0;
    int lost = 0;
    int rejected = 0;
    int ignored = 0;
    int tunedChannel = 0;
    int refused = 0;
    int exhausted = 0;
    simtime_t firstTx = -1;
    simtime_t lastTx = -1;
    simtime_t confirmed = -1;
    simtime_t replyDeadline;

    void requestTransmission(simtime_t earliest)
    {
        // M.493-16 Annex 4 §3.1.8. The only external occupation is an
        // initial busy interval. Use a fresh millisecond draw per attempt.
        auto start = std::max(earliest, simtime_t(par("busyUntil")));
        auto when = start + SimTime(200 + intuniform(1, 50), SIMTIME_MS);
        if (caller || when <= replyDeadline)
            scheduleAt(when, transmit);
    }

    void sendSequence()
    {
        bool able = caller || par("able").boolValue();
        auto wire = encodeDsc({own, peer, channel, caller ? RQ : BQ, able});
        auto packet = new Packet(caller ? "VHF 70 routine RQ" : able ? "VHF 70 able BQ" : "VHF 70 busy BQ",
                                 makeShared<BytesChunk>(wire));
        auto duration = SimTime(SEQUENCE_BITS / 1200.0);
        sendDelayed(packet, duration, "radioOut");
        if (firstTx < SIMTIME_ZERO)
            firstTx = simTime();
        lastTx = simTime();
        if (caller) {
            ++attempts;
            waiting = true;
            scheduleAt(simTime() + duration + SimTime(300, SIMTIME_S), timeout);
        }
        else {
            ++replies;
            tunedChannel = able ? channel : 0;
        }
        EV_INFO << (caller ? "RQ" : "BQ") << " from " << own << " to " << peer
                << " proposed channel " << channel << " able=" << able << endl;
    }

  protected:
    void initialize() override
    {
        auto id = [&](const char *name) {
            auto value = par(name).intValue();
            if (value < 100000000 || value > 999999999)
                throw cRuntimeError("Expected nine-digit ship MMSI");
            return static_cast<int>(value);
        };
        own = id("mmsi");
        peer = id("peerMmsi");
        auto selected = par("workingChannel").intValue();
        if (peer == own || (selected != 8 && selected != 72) || par("loseFirstReplies").intValue() < 0 ||
            par("operatorDelay").doubleValue() < 5 || par("operatorDelay").doubleValue() > 270 ||
            par("busyUntil").doubleValue() < 0)
            throw cRuntimeError("Invalid manual DSC call parameters");
        channel = selected;
        transmit = new cMessage("Channel 70 access");
        timeout = new cMessage("Await routine acknowledgement");
        timeout->setSchedulingPriority(1); // Accept replies completing at the deadline.
        simtime_t start = par("callTime");
        caller = start >= SIMTIME_ZERO;
        if (caller)
            requestTransmission(start);
    }

    void handleMessage(cMessage *message) override
    {
        if (message == transmit) {
            sendSequence();
            return;
        }
        if (message == timeout) {
            if (attempts == 1)
                requestTransmission(simTime());
            else {
                waiting = false;
                ++exhausted;
            }
            return;
        }
        std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
        auto call = decodeDsc(packet->peekDataAsBytes()->getBytes());
        if (!call) {
            ++rejected;
            return;
        }
        if (call->destination != own || call->source != peer || call->channel != channel ||
            (caller ? call->eos != BQ || !waiting : call->eos != RQ || transmit->isScheduled())) {
            ++ignored;
            return;
        }
        if (!caller) {
            replyDeadline = simTime() + SimTime(270, SIMTIME_S);
            requestTransmission(simTime() + simtime_t(par("operatorDelay")));
        }
        else if (lost < par("loseFirstReplies").intValue())
            ++lost;
        else {
            cancelEvent(transmit);
            cancelEvent(timeout);
            waiting = false;
            confirmed = simTime();
            if (call->able)
                tunedChannel = channel;
            else
                ++refused;
        }
    }

    void refreshDisplay() const override
    {
        std::string status;
        if (tunedChannel)
            status = "Selected channel " + std::to_string(tunedChannel);
        else if (refused || replies)
            status = "Unable to comply";
        else if (waiting)
            status = "Waiting for reply";
        else if (exhausted)
            status = "No reply";
        else if (transmit && transmit->isScheduled())
            status = caller ? "Call scheduled" : "Reply pending";
        else
            status = "Listening on 70";
        getDisplayString().setTagArg("t", 0, status.c_str());
    }

    void finish() override
    {
        recordScalar("requests", attempts);
        recordScalar("replies", replies);
        recordScalar("lostReplies", lost);
        recordScalar("invalidSequences", rejected);
        recordScalar("ignored", ignored);
        recordScalar("agreedChannel", tunedChannel);
        recordScalar("busyReplies", refused);
        recordScalar("unanswered", exhausted);
        recordScalar("firstTxTime", firstTx);
        recordScalar("lastTxTime", lastTx);
        recordScalar("replyTime", confirmed);
    }

  public:
    ~RoutineDsc() override
    {
        cancelAndDelete(transmit);
        cancelAndDelete(timeout);
    }
};

Define_Module(RoutineDsc);

} // namespace inet::maritimeradio
