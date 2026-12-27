// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais.space;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;
import ardora.showcases.ais.AisMonitorBase;
import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.environment.contract.IPhysicalEnvironment;

// Each receiver has its own MMSI in the observation file.
module AisFootprintMonitor extends AisMonitorBase
{
}

// The marker enables WGS84 visibility checks in VdeSatellitePathLoss.
module AisSatelliteMonitor extends AisFootprintMonitor
{
    parameters:
        @vdesSatellite;
        @display("i=ardora/detailed/satellite_cube");
}

// Compare the local and combined footprints for the same position reports.
network AisFootprint
{
    parameters:
        int shipCount = default(2); // Number of simultaneous Class A sources.
        bool hasSatellite = default(true); // Add the space-based observer.
        bool hasHeadland = default(false); // Insert a physical obstacle in local Cartesian scenes.
        @display("bgb=570,340");
    submodules:
        geographicCoordinateSystem: <default("Wgs84EcefGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            @display("p=100,35;is=s");
        }
        physicalEnvironment: <default("PhysicalEnvironment")> like IPhysicalEnvironment if hasHeadland {
            @display("p=265,35;is=s");
        }
        radioMedium: AisRadioMedium {
            @display("p=395,35;is=s");
        }
        satellite: AisSatelliteMonitor if hasSatellite {
            mmsi = 244000003;
            @display("p=285,115");
        }
        coast[2]: AisFootprintMonitor {
            mmsi = 244000001 + index;
            @display("p=120,180,row,330");
        }
        ship[shipCount]: AisVessel {
            mmsi = 244001001 + index;
            @display("p=145,270,row,280;i=ardora/detailed/cargo");
        }
        measurement: AisMeasurementObserver {
            @display("p=510,35;is=s");
        }
}
