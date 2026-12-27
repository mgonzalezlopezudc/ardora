// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.maritime;

import inet.applications.udpapp.UdpBasicApp;

// A fixed point sensor. The field is a moving step or a finite pulse.
// Values use degC, mg/L, g/kg or micrograms/L according to quantity. Times are absolute.
simple OceanSensor extends MarineObservationSource
{
    parameters:
        @class(OceanSensor);
        string quantity @enum("degC", "oxygenMgL", "salinityGkg", "chlorophyllUgL") = default("degC");
        bool showReadings = default(false); // Show the latest measurement on the host in Qtenv.
        double initialValue = default(12);
        double background = default(12);
        double insideFront = default(16);
        double frontStartX @unit(m) = default(-10m);
        double frontSpeed @unit(mps) = default(1mps); // Zero selects constant background.
        double pulseDuration @unit(s) = default(0s); // Zero leaves the step in place.
        double responseTime @unit(s) = default(0s);
        double bias = default(0);
        double noiseStdDev = default(0);
        double resolution = default(0); // Zero disables quantization.
        double sampleEnergy @unit(J) = default(0J);
        double lastSampleTime @unit(s);
        double slowInterval @unit(s) = default(0s); // Zero disables adaptive sampling.
        double fastTrigger = default(1);
        double slowTrigger = default(0.25);
        string managerAddress = default(""); // Empty disables acoustic management.
        int managerPort = default(6000);
        bool notifyChanges = default(false);
        string alertDestination = default(""); // Optional peer to notify on a rising change.
        string alertSource = default("");
        double alertDelay @unit(s) = default(1s);
        startTime = default(0s);
        @signal[measurement](type=double);
        @statistic[measurement](source=measurement; record=vector);
        @signal[intervalReason](type=long); // 0 fixed, 1 fast trigger, 2 slow trigger, 3 hold, 4 remote write
        @statistic[intervalReason](source=intervalReason; record=vector);
        @signal[extraSampleAt](type=simtime_t);
        @statistic[extraSampleAt](source=extraSampleAt; record=vector);
        @signal[nextInterval](type=simtime_t);
        @statistic[nextInterval](source=nextInterval; record=vector);
}

// Send one local research command per interval. Triples are operation,
// transaction number and value in ms. The socket remains open for replies.
simple OceanManager extends UdpBasicApp
{
    parameters:
        @class(OceanManager);
        int loseReply = default(0); // Ignore the first matching transaction response.
        string commands;
        messageLength = 12B;
        @signal[replyOperation](type=long);
        @statistic[replyOperation](source=replyOperation; record=vector);
        @signal[intervalMs](type=long);
        @statistic[intervalMs](source=intervalMs; record=vector);
        @signal[transaction](type=long);
        @statistic[transaction](source=transaction; record=vector);
}

// Deterministic failure at gateway ingress for controlled loss experiments.
simple OceanLossGateway extends MarineObservationGateway
{
    parameters:
        @class(OceanLossGateway);
        int dropSource;
        double dropAcquisition @unit(s);
}

// Observe admitted Celsius records without consulting the field or the sensor.
simple OceanEstimate
{
    parameters:
        @class(OceanEstimate);
        string gateway;
        int sourceId;
        double maxAge @unit(s) = default(5s);
        double firstEvaluation @unit(s) = default(900ms);
        double period @unit(s) = default(1s);
        @signal[estimate](type=double);
        @statistic[estimate](source=estimate; record=vector);
}
