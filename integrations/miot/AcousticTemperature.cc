// SPDX-License-Identifier: LGPL-3.0-or-later

#include <charconv>
#include <climits>
#include <fstream>
#include <string_view>

#include "miot/applications/coap/CoapClient.h"
#include "miot/applications/coap/CoapServer.h"
#ifdef ARDORA_HAS_MIOT_SENML
#include "miot/applications/lwm2m/Senml.h"
#endif

namespace inet::maritimeiot {

using namespace inet::coap;
using Payload = std::vector<uint8_t>;

// Prefix absolute SenML names with the sensor identifier (RFC 8428 §4.5.1).
// Two private resource IDs pair a Celsius reading with its simulation time
// in milliseconds. This is a SenML payload, not a standardized LwM2M object.
#ifdef ARDORA_HAS_MIOT_SENML
static constexpr auto TEMPERATURE = "s1/32769/0/1";
static constexpr auto TIME_MS = "s1/32769/0/2";
#endif

static int64_t integer(std::string_view text)
{
    int64_t result;
    auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || result < 0)
        throw cRuntimeError("Expected a nonnegative integer in an acoustic temperature reading");
    return result;
}

class AcousticTemperatureServer : public CoapServer
{
    struct Reading {
        simtime_t time;
        simtime_t available;
        int temperature;
    };
    cMessage *sample = nullptr;
    std::vector<Reading> samples;
    size_t index = 0;

    void parseAndValidateParameters() override
    {
        CoapServer::parseAndValidateParameters();
#ifndef ARDORA_HAS_MIOT_SENML
        if (par("senml").boolValue())
            throw cRuntimeError("SenML requires MIoT's Senml.h and linked codec. Rebuild the MIoT adapter.");
#endif
        std::ifstream input(resolveResourcePath(par("sampleTrace")));
        std::string line;
        if (!std::getline(input, line) || (line != "timeNs,valueC" && line != "timeNs,valueC,availableNs"))
            throw cRuntimeError("Expected timeNs,valueC with an optional availableNs column");
        const bool delayed = line == "timeNs,valueC,availableNs";
        while (std::getline(input, line)) {
            auto split = line.find(',');
            if (split == std::string::npos)
                throw cRuntimeError("Missing temperature field");
            auto ns = integer(line.substr(0, split));
            auto end = line.find(',', split + 1);
            if (delayed != (end != std::string::npos))
                throw cRuntimeError("Temperature row does not match the trace header");
            auto celsius = integer(line.substr(split + 1, end - split - 1));
            auto availableNs = delayed ? integer(line.substr(end + 1)) : ns;
            if (ns % 1000000 || ns / 1000000 > INT_MAX || celsius > 100)
                throw cRuntimeError("Expected integer 0..100 Celsius and exact time 0..INT_MAX ms");
            auto time = SimTime(ns / 1000000, SIMTIME_MS);
            auto available = SimTime(availableNs, SIMTIME_NS);
            if (available < time || (!samples.empty() && (time <= samples.back().time || available <= samples.back().available)))
                throw cRuntimeError("Require increasing sample and publication times with no early publication");
            samples.push_back({time, available, int(celsius)});
        }
        if (samples.empty() || !input.eof())
            throw cRuntimeError("Empty or invalid acoustic temperature trace");
        sample = new cMessage("sample water temperature");
    }

    void onEndpointStart() override
    {
        CoapServer::onEndpointStart();
        while (index < samples.size() && samples[index].available <= simTime())
            publish(samples[index++]);
        if (index < samples.size())
            scheduleAt(samples[index].available, sample);
    }

    void publish(const Reading& reading)
    {
        auto value = std::to_string(reading.temperature);
        auto ms = std::to_string(reading.time.inUnit(SIMTIME_MS));
        Payload data;
        int format = 0;
#ifdef ARDORA_HAS_MIOT_SENML
        if (par("senml").boolValue()) {
            data = lwm2m::encodeSenml({{TEMPERATURE, {lwm2m::Resource::INTEGER, value}},
                                      {TIME_MS, {lwm2m::Resource::INTEGER, ms}}});
            format = lwm2m::SENML;
        }
        else
#endif
        {
            auto text = ms + "," + value;
            data.assign(text.begin(), text.end());
        }
        if (!updateResourceValue("/water", data, format))
            throw cRuntimeError("Missing MIoT /water resource");
    }

    void handleSubclassSelfMessage(cMessage *msg) override
    {
        if (msg != sample)
            return CoapServer::handleSubclassSelfMessage(msg);
        publish(samples.at(index++));
        if (index < samples.size())
            scheduleAt(samples[index].available, sample);
    }

    void onEndpointStop() override { cancelEvent(sample); CoapServer::onEndpointStop(); }
    void onEndpointCrash() override { cancelEvent(sample); CoapServer::onEndpointCrash(); }

  public:
    ~AcousticTemperatureServer() override { cancelAndDelete(sample); }
};

class AcousticTemperatureClient : public CoapClient
{
    simtime_t latest = -1;
    unsigned encodedBytes = 0;
    unsigned notAcceptable = 0;
    int64_t maxResubscriptions = 0;
    simtime_t resubscribeDelay;
    simtime_t maxSampleAge;

    void parseAndValidateParameters() override
    {
        CoapClient::parseAndValidateParameters();
        maxResubscriptions = par("maxResubscriptions").intValue();
        resubscribeDelay = par("resubscribeDelay");
        maxSampleAge = par("maxSampleAge");
        // MIoT counts the first GET and subsequent attempts in a signed int.
        if (maxResubscriptions < 0 || maxResubscriptions >= INT_MAX)
            throw cRuntimeError("Require nonnegative resubscription count below INT_MAX");
        if (resubscribeDelay <= SIMTIME_ZERO || maxSampleAge < SIMTIME_ZERO)
            throw cRuntimeError("Require nonnegative sample age limit and positive resubscription delay");
        if (maxResubscriptions && (!observeOption || requestMethodCode != COAP_CODE_GET || numRequests != 1))
            throw cRuntimeError("Temperature recovery requires a single configured Observe GET");
    }

    void onRequestFailed(uint64_t id, const char *reason, uint8_t code) override
    {
        // MIoT removes the failed registration (initial or refresh) in the base call.
        const bool registration = pendingObserveRegistrations.count(id) != 0;
        CoapClient::onRequestFailed(id, reason, code);
        if (!registration || code != 0 || !maxResubscriptions || numRequestsSent > maxResubscriptions)
            return;
        // Reuse the client's send timer and per-start send count. The first
        // configured GET consumes no recovery budget. MIoT handles stop/crash.
        auto next = simTime() + resubscribeDelay;
        if (stopTime < SIMTIME_ZERO || next < stopTime)
            scheduleNextSend(next);
    }

    void receiveSample(int format, const Payload& body)
    {
        int64_t ms, value;
#ifdef ARDORA_HAS_MIOT_SENML
        if (format == lwm2m::SENML) {
            lwm2m::Records records;
            if (!lwm2m::decodeSenml(body, records) || records.size() != 2 ||
                !records.count(TEMPERATURE) || !records.count(TIME_MS) ||
                records.at(TEMPERATURE).type != lwm2m::Resource::INTEGER ||
                records.at(TIME_MS).type != lwm2m::Resource::INTEGER)
                throw cRuntimeError("Invalid SenML temperature pack");
            ms = integer(records.at(TIME_MS).value);
            value = integer(records.at(TEMPERATURE).value);
        }
        else
#endif
        {
            std::string text(body.begin(), body.end());
            auto split = text.find(',');
            if (format != 0 || split == std::string::npos)
                throw cRuntimeError("Expected a text temperature report");
            ms = integer(text.substr(0, split));
            value = integer(text.substr(split + 1));
        }
        if (ms > INT_MAX || value > 100 || SimTime(ms, SIMTIME_MS) > simTime())
            throw cRuntimeError("Temperature or time outside the acoustic sensor profile");
        encodedBytes += body.size();
        auto time = SimTime(ms, SIMTIME_MS);
        auto age = simTime() - time;
        if (maxSampleAge > SIMTIME_ZERO && age > maxSampleAge) {
            emit(registerSignal("rejectedSampleAge"), age);
            return;
        }
        if (time > latest) {
            latest = time;
            emit(registerSignal("waterTemperature"), long(value));
            emit(registerSignal("sampleAge"), age);
        }
    }

    void onRequestCompleted(uint64_t id, const CoapPeerEndpoint& peer, const Ptr<const CoapHeader>& header,
                            const Payload& body) override
    {
        auto previous = getCompletedResponses().size();
        CoapClient::onRequestCompleted(id, peer, header, body);
        // MIoT dispatches accepted subscriptions via onObserveNotification.
        // An ordinary GET response can also complete an Observe request when
        // the server declines to establish a subscription.
        if (getCompletedResponses().size() > previous) {
            const auto& response = getCompletedResponses().back();
            if (response.code == COAP_CODE_CONTENT)
                receiveSample(response.contentFormat, response.payload);
            else if (response.code == COAP_CODE_NOT_ACCEPTABLE)
                ++notAcceptable;
        }
    }

    void onObserveNotification(const CoapClientObserveNotification& notification) override
    {
        receiveSample(notification.contentFormat, notification.payload);
    }

    void finish() override
    {
        recordScalar("encodedBytesReceived", encodedBytes);
        recordScalar("notAcceptable", notAcceptable);
        CoapClient::finish();
    }
};

Define_Module(AcousticTemperatureServer);
Define_Module(AcousticTemperatureClient);

} // namespace inet::maritimeiot
