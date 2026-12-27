// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.oceanrouting;
import ardora.showcases.oceanaccess.OceanAccess;
import ardora.networklayer.oceanrouting.RoutingProbe;

network PayloadNetwork extends OceanAccess
{
    submodules:
        probe: RoutingProbe;
}
