// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.visualizer.canvas.vdes;

import inet.common.SimpleModule;

// Samples the seabed beneath a WGS84 ECEF mobility position at whole seconds
// from zero while time < duration. Records positive depths in metres and shows
// a recent depth profile in Qtenv. Land, nodata and off-grid samples are errors.
// The manifest describes a pixel-centred east/south grid derived from
// EPSG:3395 pixels, scaled uniformly by the inverse Mercator scale at its
// WGS84 anchor. It uses metres, surfaceZ=0 and equal positive dx and dy.
// The CSV must match nx by ny exactly.
simple TrackDepthObserver extends SimpleModule
{
    parameters:
        string mobilityModule; // Relative path to the observed IMobility module.
        object manifest; // Grid dimensions, anchor, spacing, nodata and vertical datum.
        string depthData; // CSV rows of positive depths, land or the nodata marker.
        double duration @unit(s); // Positive exclusive end time for sampling.
        @class(TrackDepthObserver);
        @signal[bottomDepth](type=double);
        @statistic[bottomDepth](unit=m; record=vector);
        @display("i=ardora/block/canvas_visualizer");
}
