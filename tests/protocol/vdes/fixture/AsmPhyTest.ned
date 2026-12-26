import inet.mobility.static.StationaryMobility;
import ardora.physicallayer.wireless.vdes.VdesRadio;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

simple AsmPhyProbe
{
    parameters:
        bool timing;
        int timingChannel = default(0);
        @class(::inet::vdes::test::AsmPhyProbe);
    gates:
        output sendOut[2];
        input receiveIn[6];
}

module AsmPhyStation
{
    parameters:
        @networkNode;
        bool vdesEquipment = true;
    gates:
        input radioIn;
        output radioOut[2];
    submodules:
        mobility: StationaryMobility;
        tx: VdesRadio {
            initialRadioMode = "transmitter";
            receiver.analogModel.defaultCenterFrequency = 161.950MHz;
        }
        rx[2]: VdesRadio {
            initialRadioMode = "receiver";
            receiver.analogModel.defaultCenterFrequency = index == 0 ? 161.950MHz : 162.000MHz;
        }
    connections allowunconnected:
        radioIn --> tx.upperLayerIn;
        for i=0..1 {
            rx[i].upperLayerOut --> radioOut[i];
        }
}

network AsmPhyTest
{
    submodules:
        radioMedium: VdesRadioMedium;
        station[3]: AsmPhyStation;
        probe: AsmPhyProbe;
    connections allowunconnected:
        probe.sendOut[0] --> station[0].radioIn;
        probe.sendOut[1] --> station[1].radioIn;
        for i=0..1 {
            station[2].radioOut[i] --> probe.receiveIn[i];
            station[0].radioOut[i] --> probe.receiveIn[2+i];
            station[1].radioOut[i] --> probe.receiveIn[4+i];
        }
}
