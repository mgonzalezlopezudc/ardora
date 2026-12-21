// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.examples.ais;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;

// Runs a fleet with externally prepared motion and an optional observer for comparing
// transmissions with reception at selected stations.
//
network ImportedAisFleet
{
    parameters:
        int fleetSize; // Number of vessels in the simulated fleet.
        bool recordObservations = default(false); // Enable the observer for comparing AIS transmissions and receptions.
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation;
        ship[fleetSize]: AisVessel;
        measurement: AisMeasurementObserver if recordObservations;
}
