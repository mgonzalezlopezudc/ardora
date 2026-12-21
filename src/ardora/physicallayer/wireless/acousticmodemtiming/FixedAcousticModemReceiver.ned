// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acousticmodemtiming;

import ardora.physicallayer.wireless.acousticthreshold.AcousticReceiver;

// Threshold receiver for headerless fixed-modem service units.
module FixedAcousticModemReceiver extends AcousticReceiver
{
    parameters:
        @class(FixedAcousticModemReceiver);
        @display("i=ardora/block/acoustic_rx");
}
