// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.vdes;

import ardora.physicallayer.wireless.ais.AisTunableRadio;

// Checks the station's transmission history for overlap with a received frame. The
// coordinator uses the service identity and isolation policy to determine whether
// reception is impaired.
//
module VdesCoSiteRadio extends AisTunableRadio
{
    parameters:
        string transmissionCoordinatorModule; // Path to the station coordinator that arbitrates shared radio equipment.
        int vdesService; // Local service code. AIS uses 0, ASM 1, terrestrial VDE 2 and satellite VDE 3.
        // A threshold in (0, 1] enables training detection and allows the satellite MAC
        // to reject grants with a different code from the selected bulletin.
        // This assumes a fixed code per satellite. Zero disables detection.
        double bulletinCorrelation = default(0);
        @signal[bulletinSS0Offset](type=long); // SS0 peak in chips relative to the attempted reception start.
        @signal[bulletinSS1Offset](type=long); // SS1 peak in chips relative to the attempted reception start.
        @signal[bulletinCodes](type=long); // Bit 0 for SS0 and bit 1 for SS1, independent of payload decoding.
        @class(VdesCoSiteRadio);
        @signal[coSiteDrop](type=long); // Reception lost to an overlapping local transmission under the isolation policy.
}
