// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.networklayer.oceanrouting;

// Showcase-only byte source and sink.
simple RoutingProbe
{
    parameters:
        bool oversized = default(false);
        @class(RoutingProbe);
    gates:
        input in @loose;
}
