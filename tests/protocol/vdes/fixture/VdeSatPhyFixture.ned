import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import ardora.node.vdes.VdesSatellite;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdeSatRadioPort;
import ardora.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;

simple VdeSatPhyProbe
{
    parameters:
        string scenario;
        int variant = default(0);
        @class(::inet::vdes::test::VdeSatPhyProbe);
    gates:
        output uplink;
        output downlink;
        output interfering;
        input atShip;
        input atSatellite;
}

network VdeSatPhyFixture
{
    parameters:
        double earthRadius @unit(m) = default(6378137m);
        double altitude @unit(m) = default(600000m);
        double shipX @unit(m) = default(6378137m);
        double shipY @unit(m) = default(0m);
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem;
        radioMedium: VdesSatelliteRadioMedium;
        satellite: VdesSatellite {
            enableBulletin = false;
            mobility.initialX = parent.earthRadius + parent.altitude;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
        }
        vessel: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            mobility.initialX = parent.shipX;
            mobility.initialY = parent.shipY;
            mobility.initialZ = 0m;
        }
        shipRadio: VdeSatRadioPort {
            satellite = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.vessel.mobility";
        }
        otherDownlink: VdeSatRadioPort {
            satellite = true;
            listen = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.satellite.mobility";
        }
        probe: VdeSatPhyProbe;
    connections allowunconnected:
        probe.uplink --> shipRadio.transmitIn;
        probe.downlink --> satellite.satIn;
        probe.interfering --> otherDownlink.transmitIn;
        satellite.satOut --> probe.atSatellite;
        shipRadio.receiveOut --> probe.atShip;
}
