// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimeservices;

import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

// A western control station and an eastern backup use separate terrestrial
// resources. The vessel starts in the western cell, pauses in the overlap,
// then crosses into the eastern cell.
network WarningPassage
{
    parameters:
        @display("bgb=680,350");
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            @display("p=120,40;is=s");
            sceneLatitude = 43.36deg;
            sceneLongitude = -8.38deg;
        }
        radioMedium: VdesRadioMedium {
            @display("p=340,40;is=s");
        }
        shore[2]: VdesShoreStation {
            mmsi = 2240001 + index;
            terMac.controllerId = index + 1;
            terMac.bulletinPriority = 1 - index;
            terMac.bulletinFrameOffset = index * 3;
            terMac.bulletinLifetimeMinutes = 15;
            terMac.bulletinWest = index == 0 ? -108000 : -5030;
            terMac.bulletinEast = index == 0 ? -5026 : 108000;
            terMac.firstAscPosition = index == 0 ? 9 : 12;
            terMac.lastAscPosition = index == 0 ? 11 : 14;
            terMac.firstAllocationLane = index == 0 ? 1 : 3;
            terMac.uplinkLanes = default(index == 0 ? 2 : 5);
            mobility.initialX = index == 0 ? -800m : 800m;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
            @display("p=100,125,row,480");
        }
        ship: VdesVessel {
            mmsi = 224990081;
            aisProfile = "scripted";
            mobility.typename = "VdesSatelliteTrajectory";
            @display("p=330,260");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            viewScale = "0.3 0.3";
            viewTranslation = "340 225";
            @display("p=560,40;is=s");
        }
}
