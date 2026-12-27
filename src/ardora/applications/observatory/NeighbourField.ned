// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatory;

import inet.applications.udpapp.UdpBasicApp;

// A three-station, directed-ring exchange of timestamped synthetic readings.
simple NeighbourField extends UdpBasicApp
{
    parameters:
        messageLength = 100B;
        int stationId; // 0..2, unique within this experiment
        double reading; // Local measurement, not field truth at other stations
        double maxAge @unit(s) = default(5s); // Exclusive age limit
        double target0 @unit(m) = default(5m); // First unsensed location on the x axis
        double target1 @unit(m) = default(15m); // Second unsensed location on the x axis
        bool exchange = default(true);
        @class(NeighbourField);
        @signal[coverage](type=long);
        @signal[sum](type=double);
        @signal[fieldCoverage](type=long);
        @signal[fieldValid0](type=long);
        @signal[fieldValid1](type=long);
        @signal[fieldEstimate0](type=double);
        @signal[fieldEstimate1](type=double);
        @statistic[coverage](source=coverage;record=vector);
        @statistic[sum](source=sum;record=vector);
        @statistic[fieldCoverage](source=fieldCoverage;record=vector);
        @statistic[fieldValid0](source=fieldValid0;record=vector);
        @statistic[fieldValid1](source=fieldValid1;record=vector);
        @statistic[fieldEstimate0](source=fieldEstimate0;record=vector);
        @statistic[fieldEstimate1](source=fieldEstimate1;record=vector);
}
