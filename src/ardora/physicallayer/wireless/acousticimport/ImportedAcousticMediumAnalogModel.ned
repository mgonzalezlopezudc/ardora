// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acousticimport;

import inet.physicallayer.wireless.common.analogmodel.dimensional.DimensionalMediumAnalogModel;

// Uses a bounded frequency grid for imported channel gain.
module ImportedAcousticMediumAnalogModel extends DimensionalMediumAnalogModel
{
    parameters:
        @class(ImportedAcousticMediumAnalogModel);
        @display("i=ardora/block/acoustic_multipath");
}
