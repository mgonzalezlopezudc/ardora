// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais.trafficdensity;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.mobility.contract.IMobility;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// Allows a vessel's antenna to follow a separate trajectory from the mobility used to
// generate AIS reports.
//
module TrafficVessel extends AisVessel
{
    parameters:
        bool independentAntenna = default(false); // Add a separate mobility model for the antenna.
        int canvasX; // Horizontal position of the vessel icon in the fleet diagram.
        int canvasY; // Vertical position of the vessel icon in the fleet diagram.
        string horizontalTrajectory = default(""); // Horizontal track specification for the vessel scenario.
        @display("i=ardora/detailed/cargo;is=vs");
    submodules:
        antennaMobility: <default("StationaryMobility")> like IMobility if independentAntenna {
            @display("p=100,240;is=s");
        }
}

// Allows the receiving antenna position to differ from the position reported by the shore
// station.
//
module TrafficShore extends AisShoreStation
{
    parameters:
        bool independentAntenna = default(false); // Add a separate mobility model for the antenna.
    submodules:
        antennaMobility: <default("StationaryMobility")> like IMobility if independentAntenna {
            @display("p=100,240;is=s");
        }
}

// Varies the number of reporting vessels sharing two AIS channels. Enable detailed
// measurements to relate receiver observations to individual transmissions.
//
network AisTrafficDensity
{
    parameters:
        int fleetSize; // Number of vessels in the simulated fleet.
        // Keep the compact study's 25-vessel rows for large fleets.
        int columns = default(fleetSize <= 120 ? 16 : 25); // Number of labels per row at 1x.
        int canvasWidth = default(columns * 62);
        int groupGap = default(0); // Extra canvas space before the distant group.
        int canvasHeight = default(max(300, 120 + 38 * int(ceil(fleetSize / columns)) + groupGap));
        @display("bgb=$canvasWidth,$canvasHeight");
        bool detailed = default(false); // Enable the observer that records individual AIS events.
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            @display("p=125,40;is=s");
        }
        radioMedium: AisRadioMedium {
            @display("p=335,40;is=s");
        }
        shore: TrafficShore {
            parameters:
                mmsi = 1234500;
                @display("p=895,40;i=ardora/detailed/coaststation");
        }
        ship[fleetSize]: TrafficVessel {
            parameters:
                mmsi = 244001001 + index;
                canvasX = 31 + 62 * (index % parent.columns);
                canvasY = 120 + 38 * int(floor(index / parent.columns)) + (index >= 100 ? parent.groupGap : 0);
                @display("p=$canvasX,$canvasY");
        }
        measurement: AisMeasurementObserver if detailed {
            @display("p=555,40;is=s");
        }
}

// Adds a canvas scene to the traffic density experiment for visual inspection of the
// fleet.
//
network AisTrafficDensityView extends AisTrafficDensity
{
    parameters:
        @display("bgb=$canvasWidth,$canvasHeight,#d9eaf4");
    submodules:
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                viewScale = default("0.7 0.7");
                viewTranslation = "55 100";
                @display("p=720,40;is=s");
        }
}
