// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.maritime;

// Carry observations until the vehicle returns with a usable clock fit.
simple SurveyReturnGateway extends MarineObservationGateway
{
    parameters:
        string missionModule;
        string syncModule;
        int returnState = default(12); // MISSION_COMPLETE in CooperativeDockingVehicleApp.
        @class(SurveyReturnGateway);
}

// Issue one coastal warning when a fresh high reading first arrives.
simple CoastalWatch extends MarineObservationSink
{
    parameters:
        numericPayload = true;
        numericUnit = "degC";
        maxBatchItems = 0;
        double alarmThreshold = default(15); // Celsius
        double warningAge @unit(s) = default(45s);
        string warningAddress;
        int warningPort;
        @signal[warningSource](type=long);
        @statistic[warningSource](record=vector);
        @class(CoastalWatch);
}
