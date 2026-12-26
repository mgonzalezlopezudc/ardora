import ardora.physicallayer.wireless.vdes.VdesRadio;

module ScriptedAsmRadio extends VdesRadio
{
    parameters:
        initialRadioMode = "transmitter";
        antenna.mobilityModule = "^.^.scriptedMobility";
        receiver.energyDetection = -109dBm;
        receiver.analogModel.defaultCenterFrequency = 161.950MHz;
        receiver.analogModel.defaultBandwidth = 16kHz;
        receiver.analogModel.defaultSensitivity = -109dBm;
}

module ScriptedVdeTerRadio extends VdesRadio
{
    parameters:
        initialRadioMode = "transmitter";
        antenna.mobilityModule = "^.^.scriptedMobility";
        receiver.energyDetection = -109dBm;
        receiver.analogModel.defaultCenterFrequency = 157.2375MHz;
        receiver.analogModel.defaultBandwidth = 100kHz;
        receiver.analogModel.defaultSensitivity = -109dBm;
}
