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
        @signal[waterTemperature](type=long);
        @signal[sampleAge](type=simtime_t);
        @statistic[waterTemperature](record=vector,last,count);
        @statistic[sampleAge](unit=s; record=stats,vector);
}
