package ardora.aisnmea;

import inet.emulation.transportlayer.udp.ExtLowerUdp;

// Releases the Linux UDP descriptor after INET 4.8.0 removes its scheduler callback.
simple AisNmeaLiveUdp extends ExtLowerUdp
{
    parameters:
        @class(AisNmeaLiveUdp);
}
