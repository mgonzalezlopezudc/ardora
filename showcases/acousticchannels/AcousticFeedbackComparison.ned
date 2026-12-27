// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.acousticchannels;

import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import ardora.physicallayer.wireless.acousticthreshold.AcousticFeedbackSource;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;

network AcousticFeedbackComparison extends AcousticChannelComparison
{
    submodules:
        feedbackMedium: AcousticRadioMedium {
            @display("p=170,38;is=s");
        }
        feedbackSource: AcousticFeedbackSource {
            dataReceiver = "^.receiver";
            dataTransmitter = "^.transmitter";
            returnTransmitter = "^.returnTransmitter";
            @display("p=570,205;is=s");
        }
        returnTransmitter: GenericRadio {
            antenna.mobilityModule = "^.^.buoyPosition";
            radioMediumModule = "feedbackMedium";
            @display("p=410,205;is=s");
        }
        returnReceiver: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            radioMediumModule = "feedbackMedium";
            @display("p=236,232;is=s");
        }
        feedbackSink: PassivePacketSink {
            @display("p=65,255;is=s");
        }
    connections allowunconnected:
        feedbackSource.out --> returnTransmitter.upperLayerIn;
        returnReceiver.upperLayerOut --> feedbackSink.in;
}
