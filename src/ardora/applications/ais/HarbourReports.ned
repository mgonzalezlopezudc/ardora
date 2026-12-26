// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.ais;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// A fixed station can publish DAC 001/FI 31 observations and Message 21
// reports on behalf of aids. Receivers reconstruct state from decoded bits only.
simple HarbourReports extends SimpleModule like IApp
{
    parameters:
        xml schedule = default(xml("<reports/>")); // Absolute simulation times in increasing order.
        int epochSeconds; // UTC Unix time at simulation time zero, shared by sender and receiver.
        double maxWeatherAge @unit(s) = default(30min); // Disambiguates the day of month on air.
        @signal[weatherAge](type=simtime_t); // Since the start of the reported UTC minute.
        @statistic[weatherAge](source=weatherAge; unit=s; record=stats,vector);
        @signal[weatherReport](type=string); // Latest accepted observation.
        @signal[aidReport](type=string); // Name and status from the received aid.
        @class(ais::HarbourReports);
        @display("i=ardora/block/ais_transponder");
    gates:
        input socketIn;
        output socketOut;
}
