// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryfleet;

// Each array maintains an individual battery, sample stream and queue per instrument.
simple SeabedArray
{
    parameters:
        int sites;
        double initialEnergy @unit(J) = default(99J);
        bool adaptive;
        double lossScale = default(1);
        @class(SeabedArray);
    gates:
        input in @directIn;
}

simple SurveyVehicle
{
    parameters:
        double battery @unit(J) = default(240000J);
        double inputPower @unit(W) = default(195.8W);
        double efficiency = default(0.865);
        bool beaconAvailable = default(true);
        bool peerRanging = default(true);
        bool correctPosition = default(true);
        @class(SurveyVehicle);
    gates:
        input in @directIn;
}

simple DispatchDock
{
    parameters:
        bool recover;
        bool faults;
        string trace;
        @class(DispatchDock);
    gates:
        input in @directIn;
}

simple FleetGateway
{
    parameters:
        bool recover;
        bool faults;
        @class(FleetGateway);
    gates:
        input in @directIn;
}

simple WatchStation
{
    parameters:
        int sites;
        int days;
        string trace;
        @class(WatchStation);
    gates:
        input in @directIn;
}
