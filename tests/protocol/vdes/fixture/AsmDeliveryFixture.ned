import ardora.physicallayer.wireless.vdes.VdesRadio;
import ardora.applications.ais.AisReporting;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.common.lifecycle.NodeStatus;
import ardora.linklayer.vdes.asm.AsmMac;
import inet.mobility.static.StationaryMobility;
import ardora.physicallayer.wireless.vdes.AsmRadioPort;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

simple DeliveryFixtureMac extends AsmMac
{
    parameters:
        string drop;
        int variant;
        @class(::inet::vdes::test::DeliveryFixtureMac);
}

simple AsmDeliveryProbe
{
    parameters:
        string scenario;
        int variant = default(0);
        int expectedRetrySlot = default(-1);
        @class(::inet::vdes::test::AsmDeliveryProbe);
    gates:
        output scriptedOut;
        output appOut[4];
        input appIn[4];
}

module AsmDeliveryStation
{
    parameters:
        @networkNode;
        bool vdesEquipment = true;
        int sourceId;
    gates:
        input appIn;
        output appOut;
    submodules:
        status: NodeStatus;
        mobility: StationaryMobility;
        reporting: AisReporting {
            mobilityModule = "^.mobility";
            geographicCoordinateSystemModule = "^.^.geographicCoordinateSystem";
            mmsi = parent.sourceId;
        }
        mac: DeliveryFixtureMac {
            sourceId = parent.sourceId;
            radioPortModule = "^.radioPort";
            reportingModule = default("^.reporting");
        }
        radioPort: AsmRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = "^.^.^.radioMedium";
        }
    connections allowunconnected:
        appIn --> mac.appIn;
        mac.appOut --> appOut;
        mac.transmitOut --> radioPort.transmitIn;
        for i=0..1 {
            radioPort.receiveOut[i] --> mac.receiveIn[i];
        }
}

network VdesAsmDeliveryFixture
{
    parameters:
        bool lateReplay = default(false);
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = default(4.5deg);
        }
        radioMedium: VdesRadioMedium;
        station[4]: AsmDeliveryStation {
            sourceId = 244001001 + index;
        }
        scriptedMobility: StationaryMobility if lateReplay {
            subjectModule = "";
        }
        scripted: VdesRadio if lateReplay {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultCenterFrequency = 161.950MHz;
            receiver.analogModel.defaultBandwidth = 16kHz;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        probe: AsmDeliveryProbe;
    connections allowunconnected:
        probe.scriptedOut --> scripted.upperLayerIn if lateReplay;
        for i=0..3 {
            probe.appOut[i] --> station[i].appIn;
            station[i].appOut --> probe.appIn[i];
        }
}
