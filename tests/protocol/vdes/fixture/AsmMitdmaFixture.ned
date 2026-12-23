import inet.mobility.static.StationaryMobility;
import ardora.physicallayer.wireless.vdes.VdesRadio;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

simple AsmMitdmaProbe
{
    parameters:
        string scenario;
        int loadSlots = default(0);
        bool queueTogether = default(false);
        bool coded = default(false);
        @class(::inet::vdes::test::AsmMitdmaProbe);
    gates:
        output appOut[2];
        input appIn[2];
        output scriptedOut;
}

network AsmMitdmaFixture
{
    submodules:
        radioMedium: VdesRadioMedium;
        station[2]: AsmAccessStation {
            sourceId = 244001001 + index;
        }
        scriptedMobility: StationaryMobility {
            subjectModule = "";
        }
        scripted: VdesRadio {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultCenterFrequency = 161.950MHz;
            receiver.analogModel.defaultBandwidth = 16kHz;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        probe: AsmMitdmaProbe;
    connections allowunconnected:
        for i=0..1 {
            probe.appOut[i] --> station[i].appIn;
            station[i].appOut --> probe.appIn[i];
        }
        probe.scriptedOut --> scripted.upperLayerIn;
}
