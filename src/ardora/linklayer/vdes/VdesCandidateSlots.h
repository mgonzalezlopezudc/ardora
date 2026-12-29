// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESCANDIDATESLOTS_H
#define __INET_VDESCANDIDATESLOTS_H

#include <array>
#include <cstdint>
#include <vector>

namespace inet::vdes {

/**
 * @ingroup maritime_vdes
 *
 * Pool whole preference tiers up to the first one that meets the quota.
 * The MAC supplies eligibility and draws from the pool. Insertion order
 * within a tier matters because a random draw selects an index.
 */
class VdesCandidateSlots
{
  private:
    std::array<std::vector<int64_t>, 5> tiers;

  public:
    void add(int tier, int64_t slot)
    {
        if (tier != 0)
            tiers.at(tier - 1).push_back(slot);
    }

    std::vector<int64_t> select(std::size_t minimum) const
    {
        std::vector<int64_t> slots;
        for (const auto& tier : tiers) {
            slots.insert(slots.end(), tier.begin(), tier.end());
            if (slots.size() >= minimum)
                return slots;
        }
        return {};
    }
};

} // namespace inet::vdes

#endif
