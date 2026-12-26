// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.miot;

import miot.applications.coap.CoapServer;
import miot.applications.coap.CoapClient;

// Publishes a trace of integer Celsius temperatures as an observable MIoT resource.
simple AcousticTemperatureServer extends CoapServer
{
    parameters:
        @class(AcousticTemperatureServer);
        string sampleTrace; // timeNs,valueC CSV with optional availableNs. Samples must fall on whole milliseconds.
        bool senml = default(false); // Use the MIoT SenML CBOR codec when available.
}

// Decodes actual MIoT GET responses and Observe updates at the buoy.
simple AcousticTemperatureClient extends CoapClient
{
    parameters:
        @class(AcousticTemperatureClient);
        int maxResubscriptions = default(0); // Extra Observe GETs per client start after failed registrations or refreshes.
        double resubscribeDelay @unit(s) = default(1s); // Wait after MIoT ends the failed exchange.
        double maxSampleAge @unit(s) = default(0s); // At reception, reject older samples. Zero disables the limit.
        @signal[rejectedSampleAge](type=simtime_t);
        @statistic[rejectedSampleAge](unit=s; record=count,vector);
        @signal[waterTemperature](type=long);
        @signal[sampleAge](type=simtime_t);
        @statistic[waterTemperature](record=vector,last,count);
        @statistic[sampleAge](unit=s; record=stats,vector);
}
