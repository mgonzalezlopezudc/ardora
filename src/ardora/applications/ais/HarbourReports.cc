// SPDX-License-Identifier: LGPL-3.0-or-later
#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/MemoryInputStream.h"
#include "inet/common/MemoryOutputStream.h"
#include "ardora/linklayer/ais/AisSocket.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <map>
#include <optional>
#include <tuple>

namespace inet::ais {

namespace {

double number(const cXMLElement& node, const char *name, double low, double high)
{
    const char *text = node.getAttribute(name);
    char *end = nullptr;
    double value = text ? strtod(text, &end) : NAN;
    if (!std::isfinite(value) || value < low || value > high || text == end || *end)
        throw cRuntimeError("Invalid %s at %s", name, node.getSourceLocation());
    return value;
}

int integer(const cXMLElement& node, const char *name, int low, int high)
{
    double value = number(node, name, low, high);
    if (value != std::trunc(value))
        throw cRuntimeError("Expected integer %s", name);
    return int(value);
}

int readSignedField(MemoryInputStream& in, int width)
{
    int sign = 1 << (width - 1);
    return (int(in.readNBitsToUint64Be(width)) ^ sign) - sign;
}

// IMO SN.1/Circ.289, DAC 001 FI 31. Fields outside the measurement
// profile carry their individual unavailable codes, including sea state 13.
std::vector<uint8_t> weatherData(const cXMLElement& event, const std::tm& utc)
{
    MemoryOutputStream out;
    auto put = [&](int value, int bits) { out.writeNBitsOfUint64Be(value, bits); };
    put(std::lround(number(event, "lon", -180, 180) * 60000), 25);
    put(std::lround(number(event, "lat", -90, 90) * 60000), 24);
    put(0, 1);
    put(utc.tm_mday, 5);
    put(utc.tm_hour, 5);
    put(utc.tm_min, 6);
    put(event.getAttribute("windKn") ? integer(event, "windKn", 0, 126) : 127, 7);
    put(127, 7);
    put(360, 9);
    put(360, 9);
    put(-1024, 11);
    put(101, 7);
    put(501, 10);
    put(511, 9);
    put(3, 2);
    put(127, 8);
    put(event.getAttribute("levelCm") ? integer(event, "levelCm", -1000, 3000) + 1000 : 4001, 12);
    put(3, 2);
    for (int i = 0; i < 3; ++i) {
        put(255, 8);
        put(360, 9);
        if (i)
            put(31, 5);
    }
    for (int i = 0; i < 2; ++i) {
        put(255, 8);
        put(63, 6);
        put(360, 9);
    }
    put(13, 4);
    put(501, 10);
    put(7, 3);
    put(510, 9);
    put(3, 2);
    put(0, 10);
    if (out.getLength() != b(304))
        throw cRuntimeError("Unexpected FI 31 application data length");
    return out.getData();
}

// M.1371-6 Annex 7 Table 71, base report. Keep the 38-bit header
// under MAC ownership, as for the other AIS application services.
std::vector<bool> aidBody(const cXMLElement& event, int second)
{
    std::vector<bool> bits;
    auto put = [&](uint32_t value, int width) {
        for (int i = width - 1; i >= 0; --i)
            bits.push_back((value >> i) & 1);
    };
    put(integer(event, "type", 0, 31), 5);
    std::string name = event.getAttribute("name") ? event.getAttribute("name") : "";
    if (name.size() > 20 || std::any_of(name.begin(), name.end(), [](char c) { return c < ' ' || c > '_'; }))
        throw cRuntimeError("Invalid AIS aid name");
    name.resize(20, '@');
    for (char c : name)
        put(c, 6);
    put(0, 1);
    put(std::lround(number(event, "lon", -180, 180) * 600000), 28);
    put(std::lround(number(event, "lat", -90, 90) * 600000), 27);
    // M.1371-6 A7-3.19.1. The exercise uses small physical
    // marks centred on their fix. A virtual mark has no physical size.
    const bool isVirtual = integer(event, "virtual", 0, 1);
    for (int width : {9, 9, 6, 6})
        put(isVirtual ? 0 : 1, width);
    put(0, 4);
    put(event.getAttribute("second") ? integer(event, "second", 0, 63) : second, 6);
    put(integer(event, "off", 0, 1), 1);
    put(0, 8);
    put(0, 1);
    put(isVirtual, 1);
    put(0, 2);
    return bits;
}

} // namespace

class HarbourReports : public ApplicationBase, public AisSocket::Callback
{
  private:
    AisSocket socket;
    cMessage *timer = nullptr;
    cXMLElementList reports;
    size_t cursor = 0;
    using Site = std::tuple<uint32_t, int, int>;
    std::map<Site, time_t> latest;
    std::string weather;
    std::map<uint32_t, std::string> aidStatus;
    int accepted = 0, suppressed = 0, stale = 0, sent = 0, failed = 0, unknown = 0;
    int aids = 0, displaced = 0, anomalies = 0, virtualAids = 0, safety = 0;
    std::optional<int> lastLevel;
    time_t now() const { return par("epochSeconds").intValue() + simTime().inUnit(SIMTIME_S); }

    void arm()
    {
        if (cursor < reports.size()) {
            auto at = reports[cursor]->getAttribute("at");
            if (!at)
                throw cRuntimeError("Missing AIS report time");
            auto due = SimTime::parse(at);
            if (due < simTime())
                throw cRuntimeError("AIS report schedule must be ordered");
            scheduleAt(due, timer);
        }
    }

    void publish(const cXMLElement& event)
    {
        std::string tag = event.getTagName();
        if (tag == "weather") {
            if (!event.getAttribute("sample") || !event.getAttribute("lon") || !event.getAttribute("lat")) {
                ++suppressed;
                return;
            }
            auto sample = SimTime::parse(event.getAttribute("sample"));
            if (sample < SIMTIME_ZERO || sample > simTime() || simTime() - sample >= SimTime(28 * 86400))
                throw cRuntimeError("Weather sample must be in the simulation history and less than 28 days old");
            time_t timestamp = par("epochSeconds").intValue() + sample.inUnit(SIMTIME_S);
            std::tm utc;
            if (!gmtime_r(&timestamp, &utc))
                throw cRuntimeError("Invalid weather sample time");
            auto bytes = weatherData(event, utc);
            EV_INFO << "FI31 sample=" << sample << " bytes=" << bytes.size() << endl;
            socket.broadcast(1, 31, bytes);
        }
        else if (tag == "aid")
            socket.broadcastAid(integer(event, "mmsi", 1, 999999999), aidBody(event, now() % 60));
        else if (tag == "safety" && event.getAttribute("text"))
            socket.broadcastSafety(event.getAttribute("text"));
        else
            throw cRuntimeError("Unknown harbour report at %s", event.getSourceLocation());
    }

    void broadcastReceived(const AisBinaryBroadcast& message, int) override
    {
        if (message.getDac() != 1 || message.getFi() != 31 || message.getApplicationDataArraySize() != 38)
            return;
        std::vector<uint8_t> bytes(38);
        for (size_t i = 0; i < bytes.size(); ++i)
            bytes[i] = message.getApplicationData(i);
        MemoryInputStream in(bytes);
        auto get = [&](int bits) { return int(in.readNBitsToUint64Be(bits)); };
        int lon = readSignedField(in, 25);
        int lat = readSignedField(in, 24);
        get(1);
        int day = get(5), hour = get(5), minute = get(6), wind = get(7);
        // Skip gust, directions and atmospheric fields up to water level.
        get(7 + 9 + 9 + 11 + 7 + 10 + 9 + 2);
        get(8); // Visibility
        int level = get(12);
        if (day == 0 || hour > 23 || minute > 59 || std::abs(lon) > 10800000 ||
            std::abs(lat) > 5400000 || level > 4001)
            return;

        // A later minute on the same day number may belong to February
        // when the receiver is already in March. Use the most recent past
        // occurrence and apply the age limit at the actual reception time.
        const time_t t = now();
        std::optional<time_t> sample;
        for (int i = 0; i <= 28; ++i) {
            const auto date = t - i * 86400;
            std::tm utc;
            if (gmtime_r(&date, &utc) && utc.tm_mday == day) {
                const auto midnight = date - utc.tm_hour * 3600 - utc.tm_min * 60 - utc.tm_sec;
                const auto candidate = midnight + hour * 3600 + minute * 60;
                if (candidate <= t) {
                    sample = candidate;
                    break;
                }
            }
        }
        if (!sample) {
            ++stale;
            return;
        }
        Site site{message.getMmsi(), lon, lat};
        const auto age = simTime() - SimTime(*sample - par("epochSeconds").intValue());
        if (age > simtime_t(par("maxWeatherAge")) ||
            (latest.count(site) && *sample <= latest.at(site))) {
            ++stale;
            return;
        }
        emit(registerSignal("weatherAge"), age);
        latest[site] = *sample;
        ++accepted;
        lastLevel = level == 4001 ? std::nullopt : std::optional<int>(level - 1000);
        weather = (wind == 127 ? "Wind unknown" : std::to_string(wind) + (wind == 126 ? "+ kn" : " kn")) +
                  (lastLevel ? "  level " + std::to_string(*lastLevel) + " cm" : "  level unknown");
        emit(registerSignal("weatherReport"), weather.c_str());
        EV_INFO << "FI31 received sampleUtc=" << *sample << " lon=" << lon << " lat=" << lat << " " << weather << endl;
    }

    void aidReceived(const AisRelayPayload& message, int) override
    {
        if (message.getBodyArraySize() < 234)
            return;
        size_t pos = 0;
        auto get = [&](int width) {
            int value = 0;
            while (width--)
                value = 2 * value + message.getBody(pos++);
            return value;
        };
        int type = get(5);
        std::string name;
        for (int i = 0; i < 20; ++i) {
            int code = get(6);
            if (code)
                name += char(code < 32 ? code + 64 : code);
        }
        get(1);
        int lon = (get(28) ^ (1 << 27)) - (1 << 27);
        int lat = (get(27) ^ (1 << 26)) - (1 << 26);
        get(30);
        get(4);
        int second = get(6);
        bool off = get(1);
        get(9);
        bool isVirtual = get(1);
        ++aids;
        virtualAids += isVirtual;
        unknown += second > 59;
        // Table 71 gives the same bit different meanings for a fixed
        // beacon and a floating mark. A virtual mark cannot drift.
        std::string aid = name;
        if (isVirtual)
            aid += "  virtual";
        else if (second > 59 || type == 0)
            aid += "  status unknown";
        else if (!off)
            aid += "  on position";
        else if (type == 3 || (type >= 5 && type <= 19)) {
            ++anomalies;
            aid += "  GNSS anomaly";
        }
        else if (type >= 20 || type == 4) {
            ++displaced;
            aid += "  off position";
        }
        else
            aid += "  position alert";
        aidStatus[message.getMmsi()] = aid;
        emit(registerSignal("aidReport"), aid.c_str());
        EV_INFO << "Message 21 mmsi=" << message.getMmsi() << " type=" << type << " lon=" << lon
                << " lat=" << lat << " second=" << second << " " << aid << endl;
    }

    void safetyBroadcastReceived(const AisSafetyBroadcast&, int) override { ++safety; }
    void broadcastCompleted(uint64_t, AisServiceResult result) override
    {
        if (result == AIS_SUCCESS)
            ++sent;
        else {
            ++failed;
            EV_WARN << "Harbour report rejected with AIS result " << int(result) << endl;
        }
    }
    void socketClosed() override {}
    void socketBound(AisServiceResult result) override
    {
        if (result != AIS_SUCCESS)
            throw cRuntimeError("Harbour AIS binding failed");
        arm();
    }

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override
    {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            socket.setOutputGate(gate("socketOut"));
            socket.setCallback(this);
            timer = new cMessage("Harbour report");
            reports = par("schedule").xmlValue()->getChildren();
            if (par("epochSeconds").intValue() <= 0 || par("maxWeatherAge").doubleValue() < 0 ||
                par("maxWeatherAge").doubleValue() >= 28 * 86400)
                throw cRuntimeError("Invalid harbour report epoch or age window");
        }
    }
    void handleMessageWhenUp(cMessage *msg) override
    {
        if (msg == timer) {
            publish(*reports.at(cursor++));
            arm();
        }
        else
            socket.processMessage(msg);
    }
    void handleStartOperation(LifecycleOperation *) override
    {
        while (cursor < reports.size() && reports[cursor]->getAttribute("at") &&
               SimTime::parse(reports[cursor]->getAttribute("at")) < simTime())
            ++cursor;
        socket.bind();
    }
    void handleStopOperation(LifecycleOperation *) override
    {
        cancelEvent(timer);
        socket.destroy();
    }
    void handleCrashOperation(LifecycleOperation *op) override { handleStopOperation(op); }
    void refreshDisplay() const override
    {
        ApplicationBase::refreshDisplay();
        auto label = weather;
        for (const auto& entry : aidStatus)
            label += "\n" + entry.second;
        getDisplayString().setTagArg("t", 0, label.c_str());
    }
    void finish() override
    {
        ApplicationBase::finish();
        recordScalar("weatherAccepted", accepted);
        recordScalar("weatherSuppressed", suppressed);
        recordScalar("weatherStale", stale);
        if (lastLevel)
            recordScalar("lastWaterLevelCm", *lastLevel);
        recordScalar("sent", sent);
        recordScalar("failed", failed);
        recordScalar("aidReports", aids);
        recordScalar("offPosition", displaced);
        recordScalar("suspectedGnssAnomalies", anomalies);
        recordScalar("unusableTimestamp", unknown);
        recordScalar("virtualAids", virtualAids);
        recordScalar("safetyReports", safety);
    }

  public:
    ~HarbourReports() override { cancelAndDelete(timer); }
};

Define_Module(HarbourReports);

} // namespace inet::ais
