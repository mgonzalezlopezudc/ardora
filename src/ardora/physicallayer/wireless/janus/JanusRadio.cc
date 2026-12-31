// SPDX-License-Identifier: LGPL-3.0-or-later
#include "ardora/physicallayer/wireless/janus/JanusStream.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/Radio.h"

namespace inet::physicallayer {

class JanusRadio : public Radio
{
    cMessage *sampleTimer = nullptr;
    JanusSampleSource *source = nullptr;

    void initialize(int stage) override
    {
        Radio::initialize(stage);
        if (stage == INITSTAGE_LAST) {
            source = dynamic_cast<JanusSampleSource *>(getSubmodule("receiver"));
            if (source && source->autonomous()) {
                sampleTimer = new cMessage("JANUS sample clock");
                scheduleAfter(source->sampleInterval(), sampleTimer);
            }
        }
    }

    void handleSelfMessage(cMessage *msg) override
    {
        if (msg != sampleTimer) {
            Radio::handleSelfMessage(msg);
            return;
        }
        for (auto packet : source->pollSamples(simTime(), isReceiverMode(getRadioMode())))
            sendUp(packet);
        scheduleAfter(source->sampleInterval(), sampleTimer);
    }

    void handleMessageWhenDown(cMessage *msg) override
    {
        if (msg == sampleTimer) {
            source->pollSamples(simTime(), false);
            scheduleAfter(source->sampleInterval(), sampleTimer);
        }
        else
            Radio::handleMessageWhenDown(msg);
    }

  public:
    ~JanusRadio() override { cancelAndDelete(sampleTimer); }
};
Define_Module(JanusRadio);

} // namespace inet::physicallayer
