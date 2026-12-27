// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.maritimeltp;

import ardora.applications.dtn.BundleExampleEndpoint;
import ardora.applications.dtn.BundleLtpCla;
import ardora.applications.dtn.BundleProtocolAgent;
import ardora.applications.dtn.BundleUdpCla;
import ardora.applications.dtn.tcpcl.BundleTcpCla;
import inet.applications.contract.IApp;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

// Same endpoint and bundle agent with one of three convergence layers.
module TransferApp like IApp
{
    parameters:
        string transport @enum("ltp","udp","tcp");
        bool sender;
        string peer = default(sender ? "sink" : "sensor");
    gates:
        input socketIn;
        output socketOut;
    submodules:
        agent: BundleProtocolAgent {
            sourceEid = parent.sender ? "dtn://sensor/" : "dtn://sink/";
            epochOffsetMs = 1000;
            producerIds = "sample";
            localServiceEids = parent.sender ? "dtn://sensor/app" : "dtn://sink/app";
            udpClaModule = parent.transport == "udp" ? "^.udp" : "";
        }
        endpoint: BundleExampleEndpoint {
            role = parent.sender ? "produce" : "consume";
        }
        ltp: BundleLtpCla if transport == "ltp" {
            agentModule = "^.agent";
            sender = parent.sender;
            peerAddress = parent.peer;
        }
        udp: BundleUdpCla if transport == "udp" {
            agentModule = "^.agent";
            peers = parent.peer + " 9010 1500";
            routes = parent.sender ? "dtn://sink/app 0" : "";
            contacts = parent.sender ? "0 2 3" : "";
            localPort = 9010;
        }
        tcp: BundleTcpCla if transport == "tcp" {
            agentModule = "^.agent";
            active = parent.sender;
            peerNodeId = parent.sender ? "dtn://sink/" : "dtn://sensor/";
            peerAddress = parent.sender ? parent.peer : "";
            connectDelay = 2s;
        }
    connections:
        socketIn --> ltp.socketIn if transport == "ltp";
        ltp.socketOut --> socketOut if transport == "ltp";
        ltp.bundleOut --> agent.bundleIn if transport == "ltp";
        socketIn --> udp.socketIn if transport == "udp";
        udp.socketOut --> socketOut if transport == "udp";
        udp.bundleOut --> agent.bundleIn if transport == "udp";
        socketIn --> tcp.socketIn if transport == "tcp";
        tcp.socketOut --> socketOut if transport == "tcp";
        endpoint.requestOut --> agent.producerIn++;
        agent.producerOut++ --> endpoint.resultIn;
        endpoint.registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> endpoint.consumerIn;
}

// Isolate the delay of feedback on a point-to-point IP link.
network Transfer
{
    parameters:
        @display("bgb=540,280");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=85,38;is=s");
        }
        scenario: ScenarioManager {
            @display("p=440,60;is=s");
        }
        sensor: StandardHost {
            @display("p=125,175;i=ardora/detailed/sensor");
        }
        sink: StandardHost {
            @display("p=415,175;i=ardora/detailed/dtn_server");
        }
    connections:
        sensor.pppg++ <--> { datarate = 1Mbps; delay = 100ms; } <--> sink.pppg++;
}
