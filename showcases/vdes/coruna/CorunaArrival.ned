// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.vdes.coruna;

import ardora.applications.ais.measurement.AisMeasurementObserver;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;
import ardora.visualizer.canvas.vdes.PortCallVisualizer;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.visualizer.canvas.scene.GeoMapCanvasVisualizer;

// A passenger ship rounds the Dique Barrié de la Maza and approaches the
// passenger quay. Both stations use one coordinator for AIS and terrestrial VDE.
network CorunaArrival
{
    parameters:
        @display("bgb=1120,752,#d9f4e3");
        @figure[mapCredit](type=label; pos=1110,744; anchor=se; halo=true; zIndex=5; text="© Instituto Hidrográfico de la Marina  ·  Noncommercial use  ·  Not for navigation");
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=120,797;is=s");
        }
        radioMedium: VdesRadioMedium {
            @display("p=330,797;is=s");
        }
        chart: GeoMapCanvasVisualizer {
            @display("p=490,797;is=s");
        }
        measurement: AisMeasurementObserver {
            includeVdes = true;
            sources = "ship";
            receivers = "shore";
            @display("p=705,797;is=s");
        }
        exchanges: PortCallVisualizer {
            shipModule = "^.ship";
            shoreModule = "^.shore";
            @display("p=925,797;is=s");
        }
        shore: VdesShoreStation {
            @display("i=ardora/detailed/coaststation");
        }
        ship: VdesVessel {
            @display("i=ardora/detailed/passenger;it=92");
        }
}
