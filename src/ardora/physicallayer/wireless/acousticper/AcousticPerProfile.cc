// SPDX-License-Identifier: LGPL-3.0-or-later

#include "ardora/physicallayer/wireless/acousticper/AcousticPerProfile.h"

#include <climits>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

namespace inet::physicallayer {

AcousticPerProfile::AcousticPerProfile(const char *fileName)
{
    std::ifstream input(fileName);
    if (!input)
        throw cRuntimeError("Cannot open acoustic PER metadata '%s'", fileName);
    std::map<std::string, std::string> values;
    std::string line;
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        auto separator = line.find('=');
        if (separator == std::string::npos || separator == 0 || separator + 1 == line.size() ||
            !values.emplace(line.substr(0, separator), line.substr(separator + 1)).second)
            throw cRuntimeError("Invalid acoustic PER metadata row '%s'", line.c_str());
    }
    auto required = [&values](const char *key) -> const std::string& {
        auto it = values.find(key);
        if (it == values.end())
            throw cRuntimeError("Missing acoustic PER metadata '%s'", key);
        return it->second;
    };
    auto number = [&required](const char *key, bool allowZero = false) {
        const auto& text = required(key);
        std::istringstream parser(text);
        double result;
        if (!(parser >> result) || !(parser >> std::ws).eof() || !std::isfinite(result) ||
            result < 0 || (!allowZero && result == 0))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
        return result;
    };
    const auto& schema = required("schema");
    qualifiedFieldProfile = schema == "acoustic-per-v3";
    phasedTiming = schema == "acoustic-per-v2" || qualifiedFieldProfile;
    if ((!phasedTiming && schema != "acoustic-per-v1") || required("conditioning") != "conditional-on-attempt" ||
        required("snirUnits") != "dB" || required("window") != "whole" ||
        required("channel") != (qualifiedFieldProfile ? "observed-mix" : "stationary-awgn"))
        throw cRuntimeError("Unsupported acoustic PER metadata schema, conditioning or SNIR units");
    profileId = required("profileId");
    if (qualifiedFieldProfile) {
        std::istringstream parser(required("sensitivityDbm"));
        if (!(parser >> sensitivityDbm) || !(parser >> std::ws).eof() || !std::isfinite(sensitivityDbm) ||
            profileId != "janus-v4-band-a-baseline-mean" || required("outOfRange") != "error" ||
            required("sensitivityConvention") != "minimum-frame-power-dBm" ||
            required("modulation") != "FH-BFSK" || required("encoding") != "1/2 convolutional, K=9, interleaved" ||
            (required("kind") != "field" && required("kind") != "synthetic"))
            throw cRuntimeError("Invalid qualified JANUS PER metadata");
        tableSha256 = required("tableSha256");
        for (const char *key : {"tableSha256", "frozenSha256", "predictorSha256", "resultsSha256", "exporterSha256"}) {
            const auto& hash = required(key);
            if (hash.size() != 64 || !std::all_of(hash.begin(), hash.end(), [](unsigned char ch) {
                    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'); }))
                throw cRuntimeError("Invalid qualified JANUS PER digest '%s'", key);
        }
        required("population");
    }
    // Either end may load a separate file for the same on-air profile ID.
    if (profileId == "bpsk-136" && (required("modulation") != "BPSK" || required("encoding") != "uncoded"))
        throw cRuntimeError("The bpsk-136 calibration requires uncoded BPSK");
    statistic = required("statistic");
    if ((statistic != "min" && statistic != "mean") || (qualifiedFieldProfile && statistic != "mean"))
        throw cRuntimeError("Unsupported acoustic PER SNIR statistic");
    centerFrequencyHz = number("centerFrequencyHz");
    bandwidthHz = number("bandwidthHz");
    double payload = number("payloadBits");
    double frame = number("frameBits");
    if (payload != std::floor(payload) || frame != std::floor(frame) || frame < payload || frame > INT_MAX)
        throw cRuntimeError("Invalid acoustic PER packet lengths");
    payloadBits = static_cast<int>(payload);
    frameBits = static_cast<int>(frame);
    if (phasedTiming) {
        if (values.find("bitrateBps") != values.end())
            throw cRuntimeError("A phased acoustic PER profile specifies durations instead of bitrate");
        preambleDuration = SimTime(number("preambleDurationSeconds"));
        headerDuration = SimTime(number("headerDurationSeconds", true));
        dataDuration = SimTime(number("dataDurationSeconds"));
        if (preambleDuration == SIMTIME_ZERO || dataDuration == SIMTIME_ZERO)
            throw cRuntimeError("Simulation time resolution cannot represent the acoustic PER phases");
    }
    else {
        bitrate = number("bitrateBps");
        headerDuration = SimTime((frameBits - payloadBits) / bitrate);
        dataDuration = SimTime(payloadBits / bitrate);
        if (headerDuration == SIMTIME_ZERO && dataDuration == SIMTIME_ZERO)
            throw cRuntimeError("Simulation time resolution cannot represent the acoustic PER frame");
    }
    if (qualifiedFieldProfile && (centerFrequencyHz != 11520 || bandwidthHz != 4160 || payloadBits != 64 ||
            frameBits != 64 || preambleDuration != SimTime(0.2) || headerDuration != SIMTIME_ZERO || dataDuration != SimTime(0.9)))
        throw cRuntimeError("Qualified JANUS PER metadata does not match the calibrated baseline");
    // Report missing fields before malformed seed or trial counts.
    for (const char *key : {"modulation", "encoding", "sensitivityConvention", "provenance", "license", "toolVersion", "seed", "trials", "uncertainty"})
        required(key);
    auto unsignedInteger = [&required](const char *key, bool positive) {
        const auto& text = required(key);
        if (!std::all_of(text.begin(), text.end(), [](unsigned char ch) { return std::isdigit(ch); }))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
        std::istringstream parser(text);
        unsigned long long value;
        if (!(parser >> value) || !(parser >> std::ws).eof() || (positive && value == 0))
            throw cRuntimeError("Invalid acoustic PER metadata '%s'", key);
    };
    unsignedInteger("seed", false);
    unsignedInteger("trials", true);
}

} // namespace inet::physicallayer
