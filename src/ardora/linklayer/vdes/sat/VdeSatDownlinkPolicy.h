// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESATDOWNLINKPOLICY_H
#define __INET_VDESATDOWNLINKPOLICY_H

#include <map>
#include <memory>
#include <optional>

#include "inet/common/INETDefs.h"

namespace inet::vdes::sat {

/** A completed attempt at a monitored radio. The clock starts there, before transport. */
struct VdeSatReport : public cObject
{
    int radioId;
    simtime_t observed;
    double watts;
    bool decoded;
};

/** Operator backhaul. In-flight reports never appear in the policy's input. */
class INET_API VdeSatReportTransport
{
  private:
    std::multimap<simtime_t, VdeSatReport> pending;

  public:
    void enqueue(const VdeSatReport& report, simtime_t delay, double errorDb);
    std::optional<simtime_t> nextDelivery() const;
    VdeSatReport pop();
    void clear() { pending.clear(); }
};

/** Bounded, observation-time history. A late strong report cannot erase a veto. */
struct INET_API VdeSatReportHistory
{
    std::optional<VdeSatReport> latest;
    std::optional<VdeSatReport> previous;
    std::optional<VdeSatReport> veto;
    bool insert(const VdeSatReport& report, double floorWatts);
};

struct VdeSatDownlinkContext
{
    const std::map<int, VdeSatReportHistory>& monitors;
    simtime_t now;
    simtime_t lifetime;
    double floorWatts;
    simtime_t horizon;
    double marginDb;
};

/** Details accompanying downlinkDecision. Age is absent if any monitor is silent. */
struct VdeSatDownlinkDecision : public cObject
{
    bool share;
    std::string reason;
    int radioId;
    uint64_t requestId = 0;
    const char *stage = nullptr;
    std::optional<simtime_t> age;
    double confidence = 0;

    VdeSatDownlinkDecision(bool share, const char *reason, int radioId = -1) :
        share(share), reason(reason), radioId(radioId) {}
};

/**
 * Register a subclass with Register_Class and select its qualified name in
 * downlinkPolicy. The MAC owns scheduling, permissions and fragment numbering.
 */
class INET_API VdeSatDownlinkPolicy : public cObject
{
  public:
    static std::unique_ptr<VdeSatDownlinkPolicy> create(const std::string& name);
    virtual bool needsReports() const { return true; }
    virtual VdeSatDownlinkDecision decide(const VdeSatDownlinkContext& context) const = 0;
};

} // namespace inet::vdes::sat

#endif
