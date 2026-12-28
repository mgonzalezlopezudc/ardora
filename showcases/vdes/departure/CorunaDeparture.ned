// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.vdes.departure;

import ardora.showcases.vdes.coruna.HarbourApproach;
import ardora.visualizer.canvas.vdes.TrackDepthObserver;

// Outbound from Centenario Norte. The same vessel receives the shore
// broadcasts in both runs. Only its acceptance window changes.
network CorunaDeparture extends HarbourApproach
{
    parameters:
        // Scale both credits with the chart and leave room for the UTC clock.
        @figure[mapCredit](type=text; pos=1110,717; font=,12);
        @figure[depthCredit](type=text; pos=1110,695; anchor=se; font=,12; halo=true; zIndex=5; text="Obra derivada de MBAR24 2024 CC-BY-NC 4.0 ihm.es");
    submodules:
        depth: TrackDepthObserver {
            mobilityModule = "^.ship.mobility";
            @display("p=590,850;is=s");
        }
}
