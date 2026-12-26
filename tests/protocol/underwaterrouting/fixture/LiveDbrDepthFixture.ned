// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.applications.contract.IApp;
import inet.common.SimpleModule;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import ardora.physicallayer.wireless.acoustic.AcousticRadioMedium;

simple LiveDbrDepthWireProbe extends SimpleModule like IApp
{
    parameters:
        int scenario;
        string interfaceTableModule = default("^.interfaceTable");
        @class(::LiveDbrDepthWireProbe);
        @lifecycleSupport;
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}

simple ScriptedDepthProducer
{
    parameters:
        int scenario = default(-1);
        @class(::ScriptedDepthProducer);
}

module ScriptedDbrRelay extends StandardHost
{
    parameters:
        bool hasOtherProducer = default(false);
    submodules:
        producer: ScriptedDepthProducer;
        other: ScriptedDepthProducer if hasOtherProducer;
}

network LiveDbrDepthFixture
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        injector: StandardHost;
        relay: ScriptedDbrRelay;
        sink: StandardHost;
        scenarioManager: ScenarioManager;
}
