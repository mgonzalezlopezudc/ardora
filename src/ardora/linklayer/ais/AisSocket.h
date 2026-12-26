// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISSOCKET_H
#define __INET_AISSOCKET_H

#include "inet/common/socket/SocketBase.h"
#include "ardora/linklayer/ais/AisMessage_m.h"
#include "ardora/linklayer/ais/AisServiceRequest_m.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Submits binary and safety messages by broadcast or addressed service and receives AIS indications for an application. Wait for a successful
 * bind before calling broadcast(). The returned request ID correlates the local result with the
 * submission.
 */
class INET_API AisSocket : public SocketBase
{
  public:
    /** Receives local service results and borrowed inbound data during processMessage(). */
    class Callback {
      public:
        virtual ~Callback() = default;
        /** Report the result of binding. Only a successful result permits new requests. */
        virtual void socketBound(AisServiceResult result) = 0;
        /** Report that the local socket has returned to the unbound state. */
        virtual void socketClosed() = 0;
        /**
         * Match the service result to the original request ID. This callback can arrive while
         * the socket is closing.
         */
        virtual void broadcastCompleted(uint64_t requestId, AisServiceResult result) = 0;
        /** Report the VDL acknowledgement result for an addressed request. */
        virtual void addressedCompleted(uint64_t requestId, AisServiceResult result) {}
        /** Inspect a borrowed addressed message delivered to this station. */
        virtual void addressedReceived(const AisAddressedMessage& message, int frequency) {}
        /** Inspect a borrowed Message 14 and its reception frequency in hertz. */
        virtual void safetyBroadcastReceived(const AisSafetyBroadcast& message, int frequency) {}
        /** Message 21 retains the logical bit representation used by the relay. */
        virtual void aidReceived(const AisRelayPayload& message, int frequency) {}
        /** Inspect the borrowed binary broadcast and its reception frequency in hertz. */
        virtual void broadcastReceived(const AisBinaryBroadcast& message, int frequency) = 0;
    };

  private:
    enum State { UNBOUND, BINDING, BOUND, CLOSING };
    State state = UNBOUND;
    uint64_t nextRequestId = 0;
    Callback *callback = nullptr;

    void sendRequest(AisServiceRequest *request);
    AisServiceRequest *makeAddressedRequest(AisServiceOperation operation, uint32_t destination, uint32_t sequence);

  public:
    /**
     * Register a non-owning callback pointer. Keep the listener alive until detached or the socket
     * is destroyed.
     */
    void setCallback(Callback *value) { callback = value; }
    /**
     * Begin asynchronous binding. Wait for Callback::socketBound() to report success before
     * submitting requests.
     */
    void bind();
    /**
     * Copy the application bytes with their designated area code and function identifier. Return the
     * ID used by Callback::broadcastCompleted().
     */
    uint64_t broadcast(uint32_t dac, uint32_t fi, const std::vector<uint8_t>& data);
    /** Submit a base-length Message 21 from a fixed station, without the name extension. */
    uint64_t broadcastAid(uint32_t aidMmsi, const std::vector<bool>& body);
    /** Submit Message 14 with six-bit AIS text. Results use broadcastCompleted(). */
    uint64_t broadcastSafety(const std::string& text);
    /** Submit a Message 6 using a sequence number unique within this destination and message type. */
    uint64_t addressedBinary(uint32_t destination, uint32_t sequence, uint32_t dac, uint32_t fi, const std::vector<uint8_t>& data);
    /** Submit a Message 12 using six-bit AIS text. */
    uint64_t addressedSafety(uint32_t destination, uint32_t sequence, const std::string& text);
    /** Return true only after successful binding and before close begins. */
    bool isOpen() const override { return state == BOUND; }
    /** Generic packet submission is unsupported and throws. Use the typed service requests instead. */
    void send(Packet *packet) override;
    /** Request closure of a bound socket. Completion is reported through Callback::socketClosed(). */
    void close() override;
    /** Reset local binding state without sending a close request. */
    void destroy() override;
    /**
     * Take ownership of the indication or packet, including on error. References passed to
     * callbacks are valid only during the call.
     */
    void processMessage(cMessage *message) override;
};

} // namespace inet::ais

#endif
