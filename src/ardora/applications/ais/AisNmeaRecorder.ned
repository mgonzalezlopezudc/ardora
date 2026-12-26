// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.ais;

import inet.common.SimpleModule;

// Converts received AIS reports to NMEA AIVDM sentences and optionally records own
// transmissions as AIVDO. The sentenceEncoded signal is emitted for each fragment even
// when file output is disabled.
//
simple AisNmeaRecorder extends SimpleModule
{
    parameters:
        string stationModule = default(""); // Path to an AIS or VDES station with reporting and either mac or aisMac.
        string outputFile = default(""); // Optional binary output file for the NMEA sentences. Empty keeps signal output only.
        bool recordOwnReports = default(true); // Include own transmissions as AIVDO sentences alongside received AIVDM sentences.
        @class(ais::AisNmeaRecorder);
        @display("i=ardora/block/maritime_logger");
        @signal[sentenceEncoded](type=string); // One checksummed NMEA sentence per fragment, including its line terminator.
}
