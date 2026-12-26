// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais.phy;

import ardora.node.ais.AisShoreStation;
import ardora.physicallayer.wireless.ais.AisRadioMedium;
import ardora.showcases.ais.AisMonitorBase;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.visualizer.canvas.common.StatisticCanvasVisualizer;
import inet.visualizer.canvas.physicallayer.MediumCanvasVisualizer;
import inet.visualizer.canvas.scene.NetworkNodeCanvasVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// A shore receiver which listens on both AIS channels without scheduling transmissions.
module AisPhyMonitor extends AisMonitorBase
{
    parameters:
        mmsi = 1234502;
        mobility.typename = "inet.mobility.static.StationaryMobility";
}

// Displays radio activity and report counts for the AIS reception experiment.
//
module AisPhyVisualization
{
    parameters:
        *.visualizationSubjectModule = "^.^";
        *.visualizationTargetModule = "^.^";
        @display("i=ardora/block/canvas_visualizer");
    submodules:
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                descriptionFigure = "description";
                viewScale = default("0.165 0.165");
                viewTranslation = default("307 117");
                @display("p=80,60");
        }
        networkNodeVisualizer: NetworkNodeCanvasVisualizer {
            parameters:
                @display("p=240,60");
        }
        mediumVisualizer: MediumCanvasVisualizer {
            parameters:
                mediumModule = "^.^.radioMedium";
                displaySignalDepartures = true;
                displaySignals = true;
                displaySignalArrivals = true;
                signalColor = "#8ae0fc";
                @display("p=80,140");
        }
        reportCountVisualizer: StatisticCanvasVisualizer {
            parameters:
                displayStatistics = true;
                signalName = "reportReceived";
                sourceFilter = "**.monitor.reporting";
                statisticExpression = "count";
                format = "Decoded reports (%v)";
                placementHint = "bottom";
                @display("p=240,140");
        }
}

// Sends AIS frames toward a monitoring station. Enable the second transmitter to compare
// reception with and without overlapping traffic.
//
network AisPhyShowcase
{
    parameters:
        bool hasInterferer = default(true); // Include the second transmitter in the reception experiment.
        @display("bgb=600,247,#254b61");
        @figure[description](type=text; pos=18,47; font=,10,bold; color=#edf8fc);
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            parameters:
                sceneLatitude = 52deg;
                sceneLongitude = 4.5deg;
                @display("p=300,215;is=vs");
        }
        radioMedium: AisRadioMedium {
            parameters:
                @display("p=107,215;is=vs");
        }
        source: AisShoreStation {
            parameters:
                mmsi = 1234500;
                @display("i=ardora/detailed/coaststation,#8ae0fc,35");
        }
        interferer: AisShoreStation if hasInterferer {
            parameters:
                mmsi = 1234501;
                @display("i=ardora/detailed/coaststation,#ffb362,35");
        }
        monitor: AisPhyMonitor;
        visualizer: AisPhyVisualization {
            parameters:
                @display("p=505,215;i=ardora/block/canvas_visualizer;is=vs");
        }
}
