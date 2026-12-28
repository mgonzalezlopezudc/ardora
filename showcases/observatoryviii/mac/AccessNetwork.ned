// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryviii.mac;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;
network AccessNetwork
{
    parameters:
        int sensors;
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        sink: StandardHost;
        sensor[sensors]: StandardHost;
}
