// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.vdes.coruna;

import ardora.applications.ais.AisNmeaRecorder;
import ardora.applications.ais.measurement.AisMeasurementObserver;

// Capture the reports actually received at the ship, including broadcasts
// unrelated to the inbound ship's own position reporting.
network HarbourApproach extends CorunaArrival
{
    parameters:
        @display("bgb=1120,895,#d9f4e3");
    submodules:
        shoreTraffic: AisMeasurementObserver {
            includeVdes = true;
            sources = "shore";
            receivers = "ship";
            @display("p=950,850;is=s");
        }
        logbook: AisNmeaRecorder {
            stationModule = "^.ship";
            recordOwnReports = false;
            @display("p=1030,797;is=s");
        }
}
