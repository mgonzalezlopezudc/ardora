import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import ardora.node.vdes.VdesSatellite;
import ardora.node.vdes.VdesVessel;
import ardora.node.vdes.VdesShoreStation;
import ardora.physicallayer.wireless.vdes.VdeSatRadioPort;
import ardora.physicallayer.wireless.vdes.VdesRadio;
import ardora.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;

simple VdeSatBulletinProbe
{
    parameters:
        string scenario;
        int variant = default(0);
        bool disrupt = default(false);
        @class(::inet::vdes::test::VdeSatBulletinProbe);
    gates:
        output uplink;
        output downlink;
        output interfering;
        output third;
        output fourth;
        output terrestrialOut;
}

network VdeSatBulletinFixture
{
    parameters:
        bool scripted = default(false);
        bool fourRadios = default(false);
        bool terrestrial = default(false);
        int extraVessels = default(0);
        bool sharing = default(false);
        int shoreCount = default(0);
        double altitude @unit(m) = default(600000m);
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem;
        radioMedium: VdesSatelliteRadioMedium;
        satellite: VdesSatellite {
            enableBulletin = !parent.scripted;
            enableSharing = parent.sharing;
            mobility.initialX = 6378137m + parent.altitude;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
        }
        vessel: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableSat = true;
            enableSatSharing = parent.sharing;
            aisProfile = default("scripted");
            enableTer = parent.terrestrial;
            hasTerApp = parent.terrestrial;
            terApp.typename = "VdeTrafficApp";
            mobility.initialX = 6378137m;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
        }
        shore[shoreCount]: VdesShoreStation {
            mmsi = 244000001 + index;
            utcEpochSeconds = 946684800;
            enableTer = true;
            terMac.controllerId = 1 + index;
            terMac.sharingSimplex = default(true);
            terMac.bulletinFrameOffset = index * 3;
            terMac.bulletinPriority = index;
            terMac.firstAscPosition = default(9);
            terMac.lastAscPosition = default(9);
            mobility.initialX = 6378137m;
            mobility.initialY = 75m * (index + 1);
            mobility.initialZ = 0m;
        }
        extra[extraVessels]: VdesVessel {
            mmsi = 244001002 + index;
            utcEpochSeconds = 946684800;
            enableSat = true;
            hasSatApp = true;
            satApp.typename = "VdeSatSocketProbe";
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            mobility.initialY = 10m * (index + 1);
            mobility.initialZ = 0m;
        }
        uplink: VdeSatRadioPort {
            satellite = false;
            listen = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.vessel.mobility";
        }
        downlink: VdeSatRadioPort {
            satellite = true;
            listen = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.satellite.mobility";
        }
        third: VdeSatRadioPort if fourRadios {
            satellite = true;
            listen = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.satellite.mobility";
        }
        fourth: VdeSatRadioPort if fourRadios {
            satellite = true;
            listen = false;
            radioMediumModule = "^.^.radioMedium";
            mobilityModule = "^.^.^.satellite.mobility";
        }
        terrestrialRadio: VdesRadio if sharing {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.vessel.mobility";
            receiver.analogModel.defaultCenterFrequency = 157.2375MHz;
            receiver.analogModel.defaultBandwidth = 100kHz;
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        probe: VdeSatBulletinProbe;
    connections allowunconnected:
        probe.uplink --> uplink.transmitIn;
        probe.downlink --> satellite.satIn;
        probe.interfering --> downlink.transmitIn;
        probe.third --> third.transmitIn if fourRadios;
        probe.fourth --> fourth.transmitIn if fourRadios;
        probe.terrestrialOut --> terrestrialRadio.upperLayerIn if sharing;
}
