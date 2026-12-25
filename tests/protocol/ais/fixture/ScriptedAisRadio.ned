// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;

// The transmitting path of AisRadioPort for scripted traffic only. No MAC
// listens here. Stations under test retain both of their receiving radios.
module ScriptedAisRadio
{
    parameters:
        string radioMediumModule;
        string mobilityModule;
        bool carrierSense = default(false);
    gates:
        input transmitIn;
    submodules:
        transmitter: Radio {
            parameters:
                initialRadioMode = "transmitter";
                radioMediumModule = parent.radioMediumModule;
                signalAnalogRepresentation = "scalar";
                antenna.mobilityModule = parent.mobilityModule;
                transmitter.typename = "AisTransmitter";
                transmitter.rampUpBits = parent.carrierSense ? 3 : 8;
                receiver.typename = "GenericReceiver";
                receiver.energyDetection = -110dBm;
                receiver.analogModel.defaultCenterFrequency = 161.975MHz;
                receiver.analogModel.defaultBandwidth = 25kHz;
        }
    connections allowunconnected:
        transmitIn --> transmitter.upperLayerIn;
}
