// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __ARDORA_VDESATBULLETINDETECTOR_H
#define __ARDORA_VDESATBULLETINDETECTOR_H

#include <array>
#include <complex>
#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

// Bipolar, chip-rate training sequence for SS0 or SS1.
INET_API std::array<double, 384> vdeSatTrainingSequence(int code);

/**
 * @ingroup maritime_vdes
 *
 * Search a chip-synchronous baseband capture for the two bulletin syncwords
 * of M.2092-2 Annex 5 §2.5.2 (Link IDs 25 and 32). Input samples are taken
 * one per chip. Supply trial carrier offsets in cycles per chip, or zero
 * for carrier-corrected input. Each result is the start chip of
 * the strongest match for SS0 or SS1 above the supplied correlation limit.
 * Optional peaks lists every local maximum meeting the threshold per code,
 * taking the strongest carrier trial at each chip.
 */
INET_API std::array<std::optional<size_t>, 2> detectVdeSatBulletins(
        const std::vector<std::complex<double>>& chips, double minimumCorrelation,
        const std::vector<double>& offsetsPerChip = {0}, std::array<std::vector<size_t>, 2> *peaks = nullptr);

} // namespace inet::physicallayer

#endif
