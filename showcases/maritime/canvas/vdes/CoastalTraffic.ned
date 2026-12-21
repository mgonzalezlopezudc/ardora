// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritime.canvas.vdes;

import ardora.examples.vdes.VdesHarbor;
import ardora.visualizer.canvas.scene.MaritimeCanvasVisualizer;

network CoastalTraffic extends VdesHarbor
{
    @display("bgb=1100,740,#040c1a");
    submodules:
        visualizer: MaritimeCanvasVisualizer {
            title = default("North Light");
            surfaceView = default(true);
            azimuth = default(0deg);
            vesselFilter = default("**.ship[*].mobility");
            sensorFilter = default("**.shore.mobility");
            minX = default(-300m);
            minY = default(-240m);
            extentX = default(600m);
            extentY = default(480m);
            depth = default(20m);
            animationSpeed = default(4);
            trailLength = default(100);
            exchangeMode = default("radio");
            @display("p=510,35");
        }
}
