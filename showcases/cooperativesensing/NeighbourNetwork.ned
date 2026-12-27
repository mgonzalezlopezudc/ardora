// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.cooperativesensing;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

network NeighbourNetwork
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        station[3]: StandardHost;
}
