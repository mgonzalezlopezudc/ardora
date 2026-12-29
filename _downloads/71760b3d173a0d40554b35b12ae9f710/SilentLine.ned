// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.underwater.silentline;

import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

// Two broadcast modems and nine listening stations on a horizontal transect.
// Station numbers in the replay run from 1 to 9, west to east.
network SilentLine
{
    parameters:
        @display("bgb=1100,450,#e2f1f5");
        @figure[scene](type=image; image="maps/silentline"; pos=0,0; size=1100,367; anchor=nw; zIndex=-3);
        @figure[title](type=text; pos=26,18; text="The Silent Line"; font=,22,bold; color=white);
        @figure[caption](type=text; pos=28,64; text="3 km across  /  400 m deep"; font=,12; color=#c4f6ff);
        @figure[west](type=text; pos=60,158; anchor=n; text="West"; font=,14,bold; color=#52ffe5);
        @figure[east](type=text; pos=1040,158; anchor=n; text="East"; font=,14,bold; color=#ffc074);
        @figure[line](type=line; points=60,245,1040,245; lineColor=#6191ac; lineWidth=1; zIndex=-1);
        @figure[scale](type=polyline; points=60,387,60,395,158,395,158,387; lineColor=#103852; lineWidth=2);
        @figure[distance](type=text; pos=109,402; anchor=n; text="300 m"; font=,12,bold; color=#103852);
        @figure[key](type=text; pos=254,407; anchor=w; text="Packets delivered per station, summed over both UDP ports"; font=,12; color=#103852);

        @figure[heard0](type=indicatorText; pos=158,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard0](source=merge(station[0].app[0].packetReceived, station[0].app[1].packetReceived); record=figure(count); targetFigure=heard0);
        @figure[heard1](type=indicatorText; pos=256,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard1](source=merge(station[1].app[0].packetReceived, station[1].app[1].packetReceived); record=figure(count); targetFigure=heard1);
        @figure[heard2](type=indicatorText; pos=354,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard2](source=merge(station[2].app[0].packetReceived, station[2].app[1].packetReceived); record=figure(count); targetFigure=heard2);
        @figure[heard3](type=indicatorText; pos=452,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard3](source=merge(station[3].app[0].packetReceived, station[3].app[1].packetReceived); record=figure(count); targetFigure=heard3);
        @figure[heard4](type=indicatorText; pos=550,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard4](source=merge(station[4].app[0].packetReceived, station[4].app[1].packetReceived); record=figure(count); targetFigure=heard4);
        @figure[heard5](type=indicatorText; pos=648,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard5](source=merge(station[5].app[0].packetReceived, station[5].app[1].packetReceived); record=figure(count); targetFigure=heard5);
        @figure[heard6](type=indicatorText; pos=746,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard6](source=merge(station[6].app[0].packetReceived, station[6].app[1].packetReceived); record=figure(count); targetFigure=heard6);
        @figure[heard7](type=indicatorText; pos=844,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard7](source=merge(station[7].app[0].packetReceived, station[7].app[1].packetReceived); record=figure(count); targetFigure=heard7);
        @figure[heard8](type=indicatorText; pos=942,169; anchor=n; textFormat="%g"; initialValue=0; font=,14,bold; color=white);
        @statistic[heard8](source=merge(station[8].app[0].packetReceived, station[8].app[1].packetReceived); record=figure(count); targetFigure=heard8);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=863,397;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=1001,397;is=s");
        }
        west: StandardHost {
            @display("p=60,245;i=ardora/detailed/acoustic_modem");
        }
        station[9]: StandardHost {
            @display("p=158,245,row,98;i=ardora/detailed/sensor;is=s");
        }
        east: StandardHost {
            @display("p=1040,245;i=ardora/detailed/acoustic_modem");
        }
}
