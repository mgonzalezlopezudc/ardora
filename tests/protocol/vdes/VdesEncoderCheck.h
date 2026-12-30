// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include "ardora/physicallayer/wireless/vdes/VdesTransmissionBits.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"

namespace inet::vdes::test {

inline const physicallayer::VdesTransmissionBits *checkEncoderInput(const physicallayer::ITransmission *tx,
    int linkId, const std::vector<uint8_t>& expected)
{
    const auto model = check_and_cast<const physicallayer::VdesTransmissionBits *>(tx->getBitModel());
    const auto& input = model->getInformationBits();
    if (input.getSize() != 8 * expected.size())
        throw cRuntimeError("Wrong encoder input length for link %d", linkId);
    for (unsigned i = 0; i < input.getSize(); ++i)
        if (input.getBit(i) != bool(expected[i / 8] & (0x80 >> (i % 8))))
            throw cRuntimeError("Link %d changed information bit %u", linkId, i);
    return model;
}

} // namespace inet::vdes::test
