// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.examples.vdes;

import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import ardora.node.ais.AisVessel;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

// Places a VDES fleet and a shore station on one VHF medium. An optional AIS-only vessel
// lets the scenario include legacy channel use.
//
network VdesHarbor
{
    parameters:
        int fleetSize = default(3); // Number of vessels in the simulated fleet.
        bool hasLegacyVessel = default(false); // Add a vessel that uses AIS without the other VDES services.
        @display("bgb=920,480,#3e7891");
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
            @display("p=335,35");
        }
        radioMedium: VdesRadioMedium {
            @display("p=150,35");
        }
        shore: VdesShoreStation {
            mmsi = 244000001;
            @display("p=240,140;i=ardora/detailed/coaststation");
        }
        ship[fleetSize]: VdesVessel {
            mmsi = 244001001 + index;
            @display("p=300,295,row,65;i=ardora/detailed/cargo");
        }
        legacy: AisVessel if hasLegacyVessel {
            mmsi = 244001900;
            @display("p=195,345;i=ardora/detailed/fishing");
        }
}
