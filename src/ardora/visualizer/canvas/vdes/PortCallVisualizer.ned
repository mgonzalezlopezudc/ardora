// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.visualizer.canvas.vdes;

import inet.common.SimpleModule;

// Show the last Class A fix decoded at shore and terrestrial short data and
// acknowledgements decoded by each radio. Place beside the two VDES stations
// on a projected canvas. The arrows persist briefly after reception.
simple PortCallVisualizer extends SimpleModule
{
    parameters:
        string shipModule; // Relative path to the moving VdesVessel.
        string shoreModule; // Relative path to the VdesShoreStation.
        double animationSpeed = default(0); // Simulation seconds per animation second, zero leaves the rate to Qtenv.
        bool showHarbourReports = default(false); // Display the ship's decoded met and aid updates.
        bool showWarnings = default(false); // Show the warning register instead of short messages.
        @class(PortCallVisualizer);
        @display("i=ardora/block/canvas_visualizer");
}
