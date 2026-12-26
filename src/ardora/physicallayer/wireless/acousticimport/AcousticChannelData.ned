// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acousticimport;

import inet.common.SimpleModule;

// Loads effective path data and binds dataset endpoints to radios. Fixed paths and
// prepared mobile tracks use the same departure time for selecting delay and
// attenuation. Both dataset versions require links in both directions for every
// pair of distinct endpoints, even if traffic flows only one way.
//
simple AcousticChannelData extends SimpleModule
{
    parameters:
        string datasetDirectory; // Directory containing the imported acoustic channel dataset.
        string endpointBindings; // Space-separated endpointId=radioPath pairs matching dataset identifiers to radios.
        bool preloadMobileTracks = default(false); // Load version 2 tracks and enforce the four import limits below.
        bool mobileReplayEnabled = default(false); // Use version 2 endpoint tracks for mobile channel replay.
        bool interpolateSnapshots = default(false); // Interpolate delay and power gain only across intervals approved by the dataset.
        int maxDatasetBytes @unit(B) = default(67108864B); // Byte budget for loading a version 2 dataset.
        int maxFrequencyRows = default(1000000); // Maximum number of frequency sample rows accepted during version 2 import.
        int maxEndpoints = default(128); // Maximum endpoint count accepted during version 2 import.
        int maxDirectedLinks = default(16384); // Maximum number of directed links in a version 2 dataset.
        @class(AcousticChannelData);
        @display("i=ardora/block/channel_profile");
}
