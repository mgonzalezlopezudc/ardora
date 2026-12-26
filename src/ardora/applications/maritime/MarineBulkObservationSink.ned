// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritime;

// Use a dedicated UDP port for the bulk format.
simple MarineBulkObservationSink extends MarineObservationSink
{
    parameters:
        acknowledgeObservations = false; // No per-record UDP acknowledgments on this service.
        double maximumAge @unit(s) = default(30s); // Age limit measured from the original creation time.
        maxPayloadBytes = 194B;
        numericPayload = false;
        maxBatchItems = 0;
        @class(MarineBulkObservationSink);
        @signal[objectReceived](type=inet::Packet); // Completion of the reassembled bulk object.
}
