// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <cmath>
#include "ardora/linklayer/ais/AisMessage_m.h"
#include "ardora/linklayer/janus/JanusAnnexD.h"

namespace inet::janus {

// Table XXII selects true heading at anchor, moored or aground, COG otherwise.
// All coordinates at the JANUS interface are absolute until wire encoding.
inline bool janusUsesTrueHeading(int status)
{
    return status == 1 || status == 5 || status == 6;
}

inline void appendJanusContact(JanusAnnexMessage& message, const ais::AisClassAPositionReport& report,
        int platform = 4, double depthMetres = 0)
{
    if (message.user != 2 || message.type != 8 || platform < 0 || platform > 15 || report.getMmsi() > 999999999)
        throw cRuntimeError("Invalid underwater AIS contact");
    auto& fields = message.fields;
    const auto existing = fields.count("extra") ? fields.at("extra") : 0;
    if (existing < 0 || existing >= 7)
        throw cRuntimeError("Underwater AIS supports one to eight contacts");
    const auto extra = fields.count("mmsi1") ? existing + 1 : 0;
    const auto suffix = std::to_string(extra + 1);
    auto coordinate = [](int raw, int limit) {
        if (raw < -limit || raw > limit)
            throw cRuntimeError("Underwater AIS requires an available position");
        return std::llround(double(raw) * 8388607 / 54000000);
    };
    const auto latitude = coordinate(report.getLatitude(), 54000000);
    const auto longitude = coordinate(report.getLongitude(), 108000000);
    const auto status = report.getNavigationStatus();
    const auto heading = janusUsesTrueHeading(status);
    const double degrees = heading ? report.getTrueHeading() : report.getCourseOverGround() / 10.0;
    fields["extra"] = extra;
    fields["mmsi" + suffix] = report.getMmsi();
    fields["latitude" + suffix] = latitude;
    fields["longitude" + suffix] = longitude;
    fields["type" + suffix] = platform;
    fields["depth" + suffix] = janusAisDepthCode(depthMetres);
    fields["speed" + suffix] = report.getSpeedOverGround() >= 1023 ? 255 : janusAisSpeedCode(report.getSpeedOverGround() / 10.0);
    fields["heading" + suffix] = degrees >= 360 ? 511 : std::min(510L, std::lround(degrees / 0.705));
    fields["status" + suffix] = status;
}

// Project only transferable values. A surface receiver cannot recover the
// unreported course or heading, original radio state, accuracy or UTC second.
inline Ptr<ais::AisClassAPositionReport> janusPositionReport(const JanusAnnexMessage& message, int index)
{
    const auto& fields = message.fields;
    if (message.user != 2 || message.type != 8 || index < 1 || index > fields.at("extra") + 1)
        throw cRuntimeError("Invalid underwater AIS contact index");
    auto get = [&](const char *name) { return fields.at(name + std::to_string(index)); };
    if (get("mmsi") > 999999999 || std::abs(get("latitude")) > 8388607 || std::abs(get("longitude")) > 16777214)
        return nullptr;
    auto report = makeShared<ais::AisClassAPositionReport>();
    report->setMmsi(get("mmsi"));
    report->setLatitude(std::lround(get("latitude") * 54000000.0 / 8388607));
    report->setLongitude(std::lround(get("longitude") * 54000000.0 / 8388607));
    report->setNavigationStatus(get("status"));
    const auto speed = get("speed");
    if (speed != 255)
        report->setSpeedOverGround(speed < 200 ? speed : speed < 250 ? 200 + 10 * (speed - 200) :
                speed < 254 ? 700 + 50 * (speed - 250) : 860);
    if (get("heading") != 511) {
        if (janusUsesTrueHeading(get("status")))
            report->setTrueHeading(std::lround(get("heading") * 0.705) % 360);
        else
            report->setCourseOverGround(std::lround(get("heading") * 7.05));
    }
    return report;
}

} // namespace inet::janus
