// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.examples.ais;

import ardora.applications.ais.AisNmeaRecorder;

// Adds an NMEA recorder to the AIS harbor. Select the station to distinguish its own
// transmissions from the reports it receives.
//
network AisNmeaHarbor extends AisHarbor
{
    submodules:
        recorder: AisNmeaRecorder;
}
