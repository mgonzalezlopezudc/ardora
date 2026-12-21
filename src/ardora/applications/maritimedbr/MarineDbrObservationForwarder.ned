//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package ardora.applications.maritimedbr;

import ardora.applications.underwaterrouting.UnderwaterDbr;

// Encodes the source payload as a maritime observation before DBR transmission.
simple MarineDbrObservationForwarder extends UnderwaterDbr
{
    parameters:
        @class(MarineDbrObservationForwarder);
}
