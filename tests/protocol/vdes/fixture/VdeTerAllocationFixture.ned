import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.static.StationaryMobility;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadio;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

channel VdeTerInvalidGrant extends ned.IdealChannel
{
    @class(::inet::vdes::test::VdeTerInvalidGrantChannel);
}

simple VdeTerAllocationProbe
{
    parameters:
        string scenario;
        int variant = default(0);
        @class(::inet::vdes::test::VdeTerAllocationProbe);
    gates:
        output scriptedOut;
}

network VdeTerAllocationFixture
{
    parameters:
        **.terMac.reuseFreeDataForRac = false;
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
        }
        radioMedium: VdesRadioMedium;
        shore: VdesShoreStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
        }
        ship[2]: VdesVessel {
            mmsi = 244001001 + index;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            terApp.typename = "VdeTerSocketProbe";
        }
        scriptedMobility: StationaryMobility {
            subjectModule = "";
        }
        scriptedRadio: VdesRadio {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultCenterFrequency = 157.2375MHz;
            receiver.analogModel.defaultBandwidth = 100kHz;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        probe: VdeTerAllocationProbe;
    connections allowunconnected:
        probe.scriptedOut --> scriptedRadio.upperLayerIn;
}
