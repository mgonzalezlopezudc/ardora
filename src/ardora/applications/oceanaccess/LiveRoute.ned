// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

// Fresh acoustic advertisements and two samples with duplicate suppression.
simple LiveRoute extends OceanPeer
{
    parameters:
        string policy = default("vapr");
        int depthM = default(0);
        bool sink = default(false);
        bool origin = default(false);
        bool duplicate = default(false); // Send the same sample twice at the origin.
        double lifetime @unit(s) = default(4s);
        @class(LiveRoute);
}
