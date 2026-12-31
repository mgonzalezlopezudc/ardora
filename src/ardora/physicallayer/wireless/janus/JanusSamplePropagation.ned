// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.propagation.ConstantSpeedPropagation;
import inet.physicallayer.wireless.common.analogmodel.dimensional.DimensionalMediumAnalogModel;

// Pair these modules for receiver-time scheduling of sample bursts.
module JanusSamplePropagation extends ConstantSpeedPropagation
{
    parameters:
        double tailDuration @unit(s) = default(0s);
        @class(JanusSamplePropagation);
}

module JanusSampleMediumAnalogModel extends DimensionalMediumAnalogModel
{
    parameters:
        @class(JanusSampleMediumAnalogModel);
}
