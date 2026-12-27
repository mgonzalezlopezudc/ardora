// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimecooperation;

import ardora.applications.underwatercooperation.CooperativePositionProbe;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeFormation
{
    @display("bgb=560,320");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        leader: StandardHost {
            @display("p=385,185;i=ardora/detailed/auv");
        }
        follower[2]: StandardHost {
            @display("p=175,130,column,110;i=ardora/detailed/auv");
        }
        probe[2]: CooperativePositionProbe {
            firstMobility = "^.leader.mobility";
            secondMobility = "^.follower[" + string(index) + "].mobility";
            @display("p=210,40,row,140;is=s");
        }
}
