// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.ais;

import ardora.applications.ais.AisReporting;
import ardora.linklayer.ais.AisMac;
import ardora.physicallayer.wireless.ais.AisRadioPort;
import inet.mobility.contract.IMobility;

// Listen on both AIS channels without scheduling any transmissions.
module AisMonitorBase
{
    parameters:
        int mmsi; // Maritime Mobile Service Identity of this receiver.
        @networkNode;
        @display("bgb=500,450;i=ardora/detailed/coaststation");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,100;is=s");
        }
        reporting: AisReporting {
            mmsi = parent.mmsi;
            mobilityModule = "^.mobility";
            geographicCoordinateSystemModule = "";
            @display("p=320,85");
        }
        mac: AisMac {
            profile = "scripted";
            @display("p=320,225");
        }
        radio: AisRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = "^.^.^.radioMedium";
            @display("p=320,365");
        }
    connections allowunconnected:
        mac.radioOut --> radio.transmitIn;
        mac.reportOut --> reporting.receiveIn;
        for i=0..1 {
            radio.receiveOut[i] --> mac.receiveIn[i];
        }
}
