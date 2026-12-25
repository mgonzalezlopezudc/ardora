// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.field;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;
import ardora.visualizer.canvas.vdes.PortCallVisualizer;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.visualizer.canvas.scene.GeoMapCanvasVisualizer;

// The archived observations drive mobility only. Each station now runs
// its own AIS scheduler. The ship and shore also exchange short texts.
network GoldenGate
{
    parameters:
        @display("bgb=1200,800");
        @figure[credit](type=label; pos=1190,790; anchor=se; halo=true; zIndex=5; text="Contains modified Copernicus Sentinel data 2025 · Unsuitable for navigation");
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=125,850;is=s");
        }
        radioMedium: VdesRadioMedium {
            @display("p=355,850;is=s");
        }
        chart: GeoMapCanvasVisualizer {
            @display("p=585,850;is=s");
        }
        measurement: AisMeasurementObserver {
            includeVdes = true;
            sources = "*";
            receivers = "shore";
            @display("p=815,850;is=s");
        }
        exchanges: PortCallVisualizer {
            shipModule = "^.ship";
            shoreModule = "^.shore";
            @display("p=1045,850;is=s");
        }
        shore: VdesShoreStation {
            @display("i=ardora/detailed/coaststation");
        }
        ship: VdesVessel {
            @display("i=ardora/detailed/cargo");
        }
        ferry: VdesVessel {
            @display("i=ardora/detailed/passenger");
        }
        second: VdesVessel {
            @display("i=ardora/detailed/passenger");
        }
}
