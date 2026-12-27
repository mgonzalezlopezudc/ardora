// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceanaccess;

// Single-task auction probe. Index zero is the authority and the other
// eight stations exchange immutable offers and expiring task leases.
simple OceanAuction
{
    parameters:
        string fault @enum("none","award","claim","late","bid") = default("none"); // Trial perturbation.
        @class(OceanAuction);
        @display("i=block/app");
    gates:
        input in;
        output out;
}
