import inet.mobility.static.StationaryMobility;
import ardora.physicallayer.wireless.janus.*;
import ardora.physicallayer.wireless.janusper.*;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.acousticper.AcousticPerMedium;

module ObservedReceiver extends JanusReceiver
{
    parameters:
        @class(inet::physicallayer::ObservedReceiver);
}

simple Study
{
    parameters:
        int row;
        int count;
        int tone;
        int pulses;
        int offset;
        int cargo;
        @class(::Study);
    gates:
        output wanted;
        output jam;
        input received;
}

network Trial
{
    submodules:
        radioMedium: AcousticRadioMedium;
        position: StationaryMobility;
        origin: StationaryMobility;
        source: JanusRadio;
        other: JanusRadio;
        sink: JanusRadio;
        probe: Study;
    connections allowunconnected:
        probe.wanted --> source.upperLayerIn;
        probe.jam --> other.upperLayerIn;
        sink.upperLayerOut --> probe.received;
}
