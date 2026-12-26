// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.mobility.static.StationaryMobility;
import ardora.applications.ais.AisReporting;
import ardora.linklayer.ais.AisMac;
import ardora.physicallayer.wireless.ais.AisRadioPort;

module ScriptedAisStation
{
    parameters:
        int mmsi;
    submodules:
        mobility: StationaryMobility;
        mac: AisMac { profile = "scripted"; }
        radio: AisRadioPort {
            parameters:
                mobilityModule = "^.^.^.mobility";
                radioMediumModule = "^.^.^.radioMedium";
        }
        reporting: AisReporting {
            parameters:
                mmsi = parent.mmsi;
                mobilityModule = "^.mobility";
                geographicCoordinateSystemModule = "";
        }
    connections allowunconnected:
        mac.radioOut --> radio.transmitIn;
        mac.reportOut --> reporting.receiveIn;
        for i=0..1 {
            radio.receiveOut[i] --> mac.receiveIn[i];
        }
}
