// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/linklayer/ais/AisSocket.h"

#include "inet/common/ProtocolTag_m.h"
#include "ardora/linklayer/ais/AisMessageSerializer.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::ais {

static void setBinaryPayload(AisServiceRequest& request, uint32_t dac, uint32_t fi, const std::vector<uint8_t>& data)
{
    request.setDac(dac);
    request.setFi(fi);
    request.setApplicationDataArraySize(data.size());
    for (size_t i = 0; i < data.size(); ++i)
        request.setApplicationData(i, data[i]);
}

void AisSocket::sendRequest(AisServiceRequest *request)
{
    request->addTag<PacketProtocolTag>()->setProtocol(&aisProtocol);
    sendOut(request);
}

void AisSocket::bind()
{
    if (state != UNBOUND)
        throw cRuntimeError("AIS socket is already binding, bound or closing");
    state = BINDING;
    isOpen_ = true;
    sendRequest(new AisServiceRequest("AIS bind"));
}

uint64_t AisSocket::broadcast(uint32_t dac, uint32_t fi, const std::vector<uint8_t>& data)
{
    if (!isOpen())
        throw cRuntimeError("AIS broadcast needs a bound socket");
    auto request = new AisServiceRequest("AIS broadcast");
    const auto id = ++nextRequestId;
    request->setOperation(AIS_BROADCAST);
    request->setRequestId(id);
    setBinaryPayload(*request, dac, fi, data);
    sendRequest(request);
    return id;
}

uint64_t AisSocket::broadcastAid(uint32_t aidMmsi, const std::vector<bool>& body)
{
    if (!isOpen())
        throw cRuntimeError("AIS aid report needs a bound socket");
    auto request = new AisServiceRequest("AIS aid report");
    const auto id = ++nextRequestId;
    request->setOperation(AIS_BROADCAST_ATON);
    request->setRequestId(id);
    request->setAidMmsi(aidMmsi);
    request->setAidBodyArraySize(body.size());
    for (size_t i = 0; i < body.size(); ++i)
        request->setAidBody(i, body[i]);
    sendRequest(request);
    return id;
}

uint64_t AisSocket::broadcastSafety(const std::string& text)
{
    if (!isOpen())
        throw cRuntimeError("AIS safety broadcast needs a bound socket");
    if (text.find(char(0)) != std::string::npos)
        throw cRuntimeError("Embedded NUL in AIS safety broadcast");
    auto request = new AisServiceRequest("AIS safety broadcast");
    const auto id = ++nextRequestId;
    request->setOperation(AIS_BROADCAST_SAFETY);
    request->setRequestId(id);
    request->setText(text.c_str());
    sendRequest(request);
    return id;
}

AisServiceRequest *AisSocket::makeAddressedRequest(AisServiceOperation operation, uint32_t destination, uint32_t sequence)
{
    if (!isOpen())
        throw cRuntimeError("AIS addressed message needs a bound socket");
    auto request = new AisServiceRequest("AIS addressed message");
    request->setOperation(operation);
    request->setRequestId(++nextRequestId);
    request->setDestination(destination);
    request->setSequence(sequence);
    return request;
}

uint64_t AisSocket::addressedBinary(uint32_t destination, uint32_t sequence, uint32_t dac, uint32_t fi, const std::vector<uint8_t>& data)
{
    auto request = makeAddressedRequest(AIS_ADDRESSED_BINARY, destination, sequence);
    setBinaryPayload(*request, dac, fi, data);
    const auto id = request->getRequestId();
    sendRequest(request);
    return id;
}

uint64_t AisSocket::addressedSafety(uint32_t destination, uint32_t sequence, const std::string& text)
{
    if (text.find(char(0)) != std::string::npos)
        throw cRuntimeError("Embedded NUL in AIS addressed safety message");
    auto request = makeAddressedRequest(AIS_ADDRESSED_SAFETY, destination, sequence);
    request->setText(text.c_str());
    const auto id = request->getRequestId();
    sendRequest(request);
    return id;
}

void AisSocket::send(Packet *packet)
{
    throw cRuntimeError("Use AisSocket::broadcast() to submit AIS data");
}

void AisSocket::close()
{
    if (state != BOUND)
        return;
    state = CLOSING;
    auto request = new AisServiceRequest("AIS close");
    request->setOperation(AIS_CLOSE);
    sendRequest(request);
}

void AisSocket::destroy()
{
    state = UNBOUND;
    isOpen_ = false;
}

void AisSocket::processMessage(cMessage *message)
{
    const std::unique_ptr<cMessage> owned(message);
    if (!belongsToSocket(message))
        throw cRuntimeError("Message belongs to a different AIS socket");
    if (const auto indication = dynamic_cast<const AisServiceIndication *>(message)) {
        switch (indication->getOperation()) {
            case AIS_BIND:
                if (state == BINDING) {
                    state = indication->getResult() == AIS_SUCCESS ? BOUND : UNBOUND;
                    isOpen_ = state == BOUND;
                    if (callback)
                        callback->socketBound(indication->getResult());
                }
                break;
            case AIS_CLOSE:
                if (state == CLOSING) {
                    destroy();
                    if (callback)
                        callback->socketClosed();
                }
                break;
            case AIS_ADDRESSED_BINARY:
            case AIS_ADDRESSED_SAFETY:
                if (callback && (state == BOUND || state == CLOSING))
                    callback->addressedCompleted(indication->getRequestId(), indication->getResult());
                break;
            case AIS_BROADCAST_ATON:
            case AIS_BROADCAST_SAFETY:
            case AIS_BROADCAST:
                if (callback && (state == BOUND || state == CLOSING))
                    callback->broadcastCompleted(indication->getRequestId(), indication->getResult());
                break;
        }
    }
    else if (callback && (state == BOUND || state == CLOSING)) {
        const auto packet = check_and_cast<Packet *>(message);
        const auto frequency = packet->getTag<SignalBandInd>()->getCenterFrequency();
        auto payload = decodeAisPayload(*packet);
        if (const auto addressed = dynamicPtrCast<const AisAddressedMessage>(payload))
            callback->addressedReceived(*addressed, frequency.get());
        else if (const auto safety = dynamicPtrCast<const AisSafetyBroadcast>(payload))
            callback->safetyBroadcastReceived(*safety, frequency.get());
        else if (payload->getMessageId() == 21)
            callback->aidReceived(*packet->peekAtFront<AisRelayPayload>(), frequency.get());
        else
            callback->broadcastReceived(*packet->peekAtFront<AisBinaryBroadcast>(), frequency.get());
    }
}

} // namespace inet::ais
