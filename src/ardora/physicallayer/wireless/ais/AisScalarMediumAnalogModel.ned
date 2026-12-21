// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.analogmodel.scalar.ScalarMediumAnalogModel;

// Restores exact silence between bursts when the AIS medium has no background noise.
module AisScalarMediumAnalogModel extends ScalarMediumAnalogModel
{
    parameters:
        @class(AisScalarMediumAnalogModel);
}
