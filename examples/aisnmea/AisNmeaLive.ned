package ardora.examples.aisnmea;

import ardora.applications.ais.AisNmeaRecorder;
import ardora.applications.aisnmealive.AisNmeaUdpApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.emulation.transportlayer.udp.ExtLowerUdp;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;

// Exports reports from the simulated harbor as NMEA sentences over loopback UDP during a
// real-time run.
//
network AisNmeaLive
{
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            mmsi = 1234500;
            @display("i=ardora/detailed/coaststation");
        }
        ship: AisVessel {
            mmsi = 244001001;
            @display("i=ardora/detailed/cargo");
        }
        recorder: AisNmeaRecorder {
            stationModule = "^.ship";
            recordOwnReports = false;
        }
        app: AisNmeaUdpApp {
            recorderModule = "^.recorder";
        }
        udp: ExtLowerUdp;
    connections allowunconnected:
        app.socketOut --> udp.appIn;
        udp.appOut --> app.socketIn;
}
