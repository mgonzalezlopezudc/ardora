package ardora.examples.aisnmea;

import ardora.applications.ais.AisNmeaRecorder;
import ardora.applications.ais.measurement.AisMeasurementObserver;
import ardora.applications.aisnmealive.AisNmeaUdpApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.emulation.transportlayer.udp.ExtLowerUdp;
import ardora.node.ais.AisShoreStation;
import ardora.node.ais.AisVessel;
import ardora.physicallayer.wireless.ais.AisRadioMedium;

// Pairs NMEA export with AIS measurements so a multipart report can be matched to the
// sentences received over UDP.
//
network AisNmeaMultipart
{
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            mmsi = 1234500;
            @display("i=ardora/detailed/coaststation");
        }
        ship[3]: AisVessel {
            mmsi = 244001001 + index;
            @display("i=ardora/detailed/cargo");
        }
        recorder: AisNmeaRecorder {
            stationModule = "^.ship[0]";
            recordOwnReports = false;
        }
        measurement: AisMeasurementObserver;
        app: AisNmeaUdpApp {
            recorderModule = "^.recorder";
        }
        udp: ExtLowerUdp;
    connections allowunconnected:
        app.socketOut --> udp.appIn;
        udp.appOut --> app.socketIn;
}
