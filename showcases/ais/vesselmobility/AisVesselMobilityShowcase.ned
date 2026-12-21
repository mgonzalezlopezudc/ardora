// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais.vesselmobility;

import inet.common.geometry.common.IGeographicCoordinateSystem;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;
import ardora.visualizer.canvas.ais.AisVesselTooltipVisualizer;
import inet.visualizer.canvas.mobility.MobilityCanvasVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// Displays vessel motion together with AIS information available at the selected
// receiver. Tooltips help compare current motion with the last received report.
//
network AisVesselMobilityShowcase
{
    parameters:
        int fleetSize = default(1); // Number of vessels in the simulated fleet.
        @display("bgb=840,460,#3e7891");
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            parameters:
                @display("p=350,30");
        }
        radioMedium: AisRadioMedium {
            parameters:
                @display("p=100,30");
        }
        shore: AisShoreStation {
            parameters:
                mmsi = 1234500;
                @display("i=ardora/detailed/coaststation");
        }
        ship[fleetSize]: AisVessel {
            parameters:
                mmsi = 244001001 + index;
                @display("i=ardora/detailed/cargo");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                viewScale = default("0.38 0.38");
                viewTranslation = default("40 75");
                @display("p=550,30");
        }
        mobilityVisualizer: MobilityCanvasVisualizer {
            parameters:
                @display("p=720,30");
        }
        vesselTooltipVisualizer: AisVesselTooltipVisualizer {
            parameters:
                vesselModuleVector = "ship";
                receiverReportingModule = "^.shore.reporting";
                @display("p=800,100");
        }
}
