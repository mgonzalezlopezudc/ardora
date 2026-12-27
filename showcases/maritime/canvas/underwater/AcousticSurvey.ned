// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritime.canvas.underwater;

import ardora.showcases.maritime.SurveyTopology;
import ardora.visualizer.canvas.scene.MaritimeCanvasVisualizer;

network AcousticSurvey extends SurveyTopology
{
    @display("bgb=1100,740,#040c1a");
    submodules:
        visualizer: MaritimeCanvasVisualizer {
            @display("p=85,40;is=s");
        }
}
