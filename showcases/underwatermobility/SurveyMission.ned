// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.underwatermobility;

import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import ardora.mobility.single.MarineTraceMobility;

// Replays a survey vehicle's BonnMotion track without a communication stack so the
// trajectory can be inspected independently.
//
network SurveyMission
{
    parameters:
        @display("bgb=360,220,#bfe3f6");
        @figure[waterDeep](type=rectangle; pos=0,115; size=360,105; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
    submodules:
        survey: MarineTraceMobility {
            @display("i=ardora/detailed/auv;p=50,50");
        }
        projection: SceneCanvasVisualizer {
            // Enlarge the short approach and sampling legs at 1x.
            viewScale = "6 4";
            viewTranslation = "-180 -75";
            @display("p=60,45;is=s");
        }
}
