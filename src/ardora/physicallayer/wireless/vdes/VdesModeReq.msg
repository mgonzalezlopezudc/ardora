// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.common.TagBase;

namespace inet::physicallayer;

// Logical blocks without an in-band link identifier carry this request to the radio.
class VdesModeReq extends TagBase
{
    uint8_t linkId;
}

// A unique SS0 or SS1 training peak at the start of this reception.
// This local indication carries no transmitter or satellite identity.
class VdeSatTrainingInd extends TagBase
{
    uint8_t code;
}
