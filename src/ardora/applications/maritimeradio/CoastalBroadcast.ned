// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimeradio;

import inet.common.SimpleModule;

// Repeat a single notice on a dedicated, scheduled broadcast service. Each
// output delivers the same bytes to one receiver through a delay-only link.
// The station serializes frames and refuses overlapping schedules.
simple CoastalBroadcast extends SimpleModule
{
    parameters:
        string service @enum("NAVTEX","NAVDAT") = default("NAVTEX");
        string text; // Printable upper-case NAVTEX text or a NAVDAT text file.
        double startTime @unit(s) = default(1s);
        double interval @unit(s) = default(120s);
        int broadcasts = default(2);
        string navtexId = default("XA01"); // B1 area, B2 subject, B3/B4 serial.
        int messageNumber = default(1); // NAVDAT number within the day.
        int destination = default(0); // NAVDAT 0 for all ships, otherwise a ship MMSI.
        @class(maritimeradio::CoastalBroadcast);
        @display("i=ardora/detailed/coaststation");
    gates:
        output radioOut[];
}

// Each receiver makes its own coverage, filtering and duplicate decisions.
// packet ordinals are one-based over all repeats heard on the input gate,
// including those sent before entry. Zero disables a scheduled fault.
simple CoastalReceiver extends SimpleModule
{
    parameters:
        string service @enum("NAVTEX","NAVDAT") = default("NAVTEX");
        double enterAt @unit(s) = default(0s);
        int mmsi;
        string excludedAreas = default("");
        string excludedSubjects = default("");
        int losePacket = default(0);
        int corruptPacket = default(0);
        @class(maritimeradio::CoastalReceiver);
        @display("i=ardora/detailed/cargo");
    gates:
        input radioIn;
}
