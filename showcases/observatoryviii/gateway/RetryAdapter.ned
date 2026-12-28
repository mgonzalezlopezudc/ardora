// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryviii.gateway;
import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// One retained observation; a sink signal supplies the experimental confirmation.
simple RetryAdapter extends SimpleModule like IApp
{
    parameters:
        double timeout @unit(s) = default(5s);
        string destination = default("10.0.1.2");
        int port = default(2000);
        @class(::ObservatoryRetryAdapter);
    gates:
        input socketIn;
        output socketOut;
}
