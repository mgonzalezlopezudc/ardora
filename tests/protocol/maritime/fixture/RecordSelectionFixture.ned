// SPDX-License-Identifier: LGPL-3.0-or-later

import ardora.applications.maritime.MarineObservationSource;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import ardora.node.vdes.VdesShoreStation;
import ardora.node.vdes.VdesVessel;
import ardora.physicallayer.wireless.vdes.VdesRadioMedium;

simple RecordSelectionSource extends MarineObservationSource
{
    parameters:
        int bodyBytes;
        double createdAt @unit(s);
        @class(::RecordSelectionSource);
}

simple RecordSelectionProbe
{
    parameters:
        int mode;
        @class(::RecordSelectionProbe);
    gates:
        input commandIn;
        input indicationIn;
        output commandOut;
        output indicationOut;
}

module RecordSelectionGateway extends StandardHost
{
    parameters:
        bool satActive;
    gates:
        input terIn;
        output terOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        terIn --> app[0].vdeSocketIn;
        app[0].vdeSocketOut --> terOut;
        satIn --> app[0].satSocketIn if satActive;
        app[0].satSocketOut --> satOut if satActive;
}

module RecordSelectionVessel extends VdesVessel
{
    parameters:
        enableTer = true;
        hasTerApp = false;
    gates:
        input commandIn;
        output indicationOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        commandIn --> terMac.appIn;
        terMac.appOut --> indicationOut;
        satIn --> satMac.appIn if enableSat;
        satMac.appOut --> satOut if enableSat;
}

network RecordSelectionFixture
{
    parameters:
        bool satActive;
        **.terMac.reuseFreeDataForRac = false;
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
        }
        radioMedium: VdesRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        probe: RecordSelectionProbe;
        sensor: StandardHost;
        gateway: RecordSelectionGateway { satActive = parent.satActive; }
        vessel: RecordSelectionVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableSat = parent.satActive;
        }
        baseStation: VdesShoreStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
        }
        shoreBridge: StandardHost;
        shore: StandardHost;
    connections allowunconnected:
        sensor.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> gateway.ethg++;
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        shoreBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        gateway.terOut --> probe.commandIn;
        probe.commandOut --> vessel.commandIn;
        vessel.indicationOut --> probe.indicationIn;
        probe.indicationOut --> gateway.terIn;
        gateway.satOut --> vessel.satIn if satActive;
        vessel.satOut --> gateway.satIn if satActive;
}
