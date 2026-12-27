// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

// Two wake-up or request/grant cycles over the acoustic radio.
simple LiveAccess extends OceanPeer
{
    parameters:
        bool reserved = default(false);
        bool separate = default(false);
        bool dropGrants = default(false);
        bool dropAcks = default(false);
        bool dropSchedule = default(false);
        double propagation @unit(s) = default(0s);
        @class(LiveAccess);
}
