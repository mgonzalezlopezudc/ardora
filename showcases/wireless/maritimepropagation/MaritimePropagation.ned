// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.wireless.maritimepropagation;

import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Records minimum desired signal power at the end of each reception for comparing
// propagation models.
//
module MaritimeLinkRadio extends GenericRadio
{
    parameters:
        @statistic[desiredSignalPower](source=receptionMinSignalPower(receptionEnded); record=vector; unit=W); // Minimum desired signal power in watts during the completed reception.
        @display("i=ardora/block/rf_radio");
}

// Compares surface propagation models on a direct link between independently positioned
// antennas. The geographic coordinate system supplies the Earth reference.
//
network MaritimePropagation
{
    parameters:
        @display("bgb=680,320");
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            @display("p=175,38;is=s");
        }
        radioMedium: ScalarRadioMedium {
            @display("p=505,38;i=ardora/block/vhf_medium;is=s");
        }
        transmitterMobility: StationaryMobility {
            @display("p=195,265;is=s");
        }
        receiverMobility: StationaryMobility {
            @display("p=485,265;is=s");
        }
        source: ActivePacketSource {
            @display("p=70,148;is=s");
        }
        transmitter: MaritimeLinkRadio {
            @display("p=195,148;i=ardora/detailed/coaststation");
        }
        receiver: MaritimeLinkRadio {
            @display("p=485,148;i=ardora/detailed/cargo");
        }
        sink: PassivePacketSink {
            @display("p=610,148;is=s");
        }
    connections allowunconnected:
        source.out --> transmitter.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
