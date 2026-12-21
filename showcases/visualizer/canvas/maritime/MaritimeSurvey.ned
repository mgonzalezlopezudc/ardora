// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.visualizer.canvas.maritime;

import inet.mobility.contract.IMobility;
import ardora.visualizer.canvas.scene.MaritimeCanvasVisualizer;

module SurveyContact
{
    @display("bgb=240,180;i=ardora/detailed/cargo");
    submodules:
        mobility: <default("inet.mobility.static.StationaryMobility")> like IMobility {
            @display("p=120,90;is=s");
        }
}

network MaritimeSurvey
{
    @display("bgb=1100,740,#040c1a");
    submodules:
        visualizer: MaritimeCanvasVisualizer {
            @display("p=550,100");
        }
        vessel[1]: SurveyContact {
            @display("p=400,200;i=ardora/detailed/research_vessel");
        }
        buoy[1]: SurveyContact {
            @display("p=750,240;i=ardora/detailed/buoy");
        }
        vehicle[1]: SurveyContact {
            @display("p=350,350;i=ardora/detailed/auv");
        }
        sensor[3]: SurveyContact {
            @display("p=250,520,row,300;i=ardora/detailed/sensor");
        }
}
