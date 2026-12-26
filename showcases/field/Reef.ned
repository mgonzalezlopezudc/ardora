// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.field;

import ardora.showcases.underwaterrouting.UnderwaterRoutingComparison;
import inet.common.scenario.ScenarioManager;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// The relays compete to forward each broadcast. A failed relay cannot overhear
// or suppress its peer. The crash uses an INET lifecycle operation.
network Reef extends UnderwaterRoutingComparison
{
    parameters:
        @display("bgb=1080,808");
        // Cover the inherited depth bands with a north-up view of the lagoon.
        @figure[header](type=rectangle; pos=0,0; size=1080,88; fillColor=#eaf4fb; lineOpacity=0; zIndex=-0.5);
        @figure[chart](type=image; image="maps/field/heron"; pos=0,88; size=1080,720; anchor=nw; zIndex=-0.5);
        @figure[heading](type=rectangle; pos=18,106; size=290,80; cornerRadius=7; fillColor=#062438; fillOpacity=0.9; lineOpacity=0);
        @figure[title](type=text; pos=35,117; anchor=nw; text="Heron Reef"; font=,16,bold; color=white);
        @figure[depths](type=text; pos=35,152; anchor=nw; text="Relay depths    A  1 m    B  3 m"; font=,11,bold; color=#86e8df);
        @figure[scale](type=polyline; points=24,774,24,780,146.9,780,146.9,774; lineWidth=3; lineColor=white);
        @figure[distance](type=text; pos=85,768; anchor=s; text="500 m"; font=,11,bold; color=white);
        @figure[credit](type=label; pos=1062,776; anchor=se; halo=true; text="Contains modified Copernicus Sentinel data 2026 · Unsuitable for navigation");
    submodules:
        scenario: ScenarioManager {
            @display("p=315,38;is=s");
        }
        projection: SceneCanvasVisualizer {
            @display("p=775,38;is=s");
        }
}
