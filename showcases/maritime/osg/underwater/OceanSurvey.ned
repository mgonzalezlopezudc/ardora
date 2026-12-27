// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritime.osg.underwater;

import ardora.showcases.maritime.SurveyTopology;
import ardora.visualizer.osg.scene.MaritimeOsgVisualizer;

network OceanSurvey extends SurveyTopology
{
    @display("bgb=520,360");
    submodules:
        visualizer: MaritimeOsgVisualizer {
            @display("p=85,40;is=s");
        }
}
