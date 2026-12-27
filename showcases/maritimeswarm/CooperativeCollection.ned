// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimeswarm;

import ardora.applications.maritime.MarineObservationRecorder;
import inet.mobility.single.TurtleMobility;
import inet.node.inet.StandardHost;
import ardora.power.consumer.SurveyPropulsionEnergyConsumer;
import inet.power.generator.AlternatingEpEnergyGenerator;

// The paired experiment follows two straight tracks at constant depth.
simple CollectionMobility extends TurtleMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear);
        @display("i=ardora/block/mission_path");
}

// Reuse the scheduled acoustic collection path with a second station and AUV.
network CooperativeCollection extends MaritimeSwarmNetwork
{
    submodules:
        eastSensor: StandardHost {
            @display("p=570,310;i=ardora/detailed/sensor");
        }
        eastMule: StandardHost {
            @display("p=500,240;i=ardora/detailed/auv");
        }
        drive[2]: SurveyPropulsionEnergyConsumer {
            @display("p=210,165,row,305;is=s");
            energySourceModule = index == 0 ? "^.dataMule.energyStorage" : "^.eastMule.energyStorage";
        }
        dock[2]: AlternatingEpEnergyGenerator {
            energySinkModule = index == 0 ? "^.dataMule.energyStorage" : "^.eastMule.energyStorage";
            @display("p=250,325,row,230;i=ardora/detailed/underwater_dock;is=s");
        }
        recorder: MarineObservationRecorder {
            @display("p=610,38;is=s");
            sourceModules = "^.sensor.app[0] ^.eastSensor.app[0]";
            sinkModule = "^.shore.app[1]";
            relayModules = "^.dataMule.app[0] ^.eastMule.app[0] ^.buoy.app[0]";
        }
}
