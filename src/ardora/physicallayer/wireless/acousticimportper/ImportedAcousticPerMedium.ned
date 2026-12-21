// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acousticimportper;

import ardora.physicallayer.wireless.acousticimport.ImportedAcousticRadioMedium;

// Replays a v2 trajectory-bound channel with paired AcousticPerRadio modules
// and synthetic PER profiles. The medium commits each eligible outcome at
// whole-frame completion.
module ImportedAcousticPerMedium extends ImportedAcousticRadioMedium
{
    parameters:
        mobileReplay = true;
        @class(AcousticPerMedium);
}
