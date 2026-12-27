// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimegatewayvde;

import ardora.applications.maritime.MarineObservationRecorder;

// Adds an observation recorder to the terrestrial VDE gateway path for correlating source
// and sink records.
//
network RecordedVdeTerGateway extends VdeTerGateway
{
    submodules:
        recorder: MarineObservationRecorder {
            @display("p=295,240;is=s");
        }
}
