// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.maritimevde;

import ardora.applications.maritime.MarineObservationSink;

// Rechecks the original observation deadline at the final UDP destination.
simple MarineDeadlineObservationSink extends MarineObservationSink
{
    parameters:
        double maximumAge @unit(s); // Age limit measured from the original creation time.
        @class(MarineDeadlineObservationSink);
}
