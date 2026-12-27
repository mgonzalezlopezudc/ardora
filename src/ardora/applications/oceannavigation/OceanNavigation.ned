// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.oceannavigation;

import ardora.applications.oceanaccess.OceanPeer;
import inet.common.SimpleModule;

// Level vehicle with synthetic inertial, velocity and pressure observations.
simple NavigationSensors extends SimpleModule
{
    parameters:
        double period @unit(s) = default(250ms);
        double latency @unit(s) = default(20ms);
        bool noisy = default(true);
        double lockLoss @unit(s) = default(100s);
        double lockReturn @unit(s) = default(100s);
        double missingDepth @unit(s) = default(100s);
        double current @unit(mps) = default(0.12mps);
        @signal[motionSample](type=inet::MotionSample);
        @class(NavigationSensors);
}

// A node with id 1 estimates its own state. Node 2 caches and echoes reports.
simple NavigationPeer extends OceanPeer
{
    parameters:
        bool useDvl = default(true);
        bool useDepth = default(true);
        bool useRanges = default(true);
        double propagationSigma @unit(s) = default(40us);
        double rateSigma = default(0); // Fractional clock-rate uncertainty.
        double turnaround @unit(s) = default(60ms);
        double captureRadius @unit(m) = default(3m);
        string survey = default("0 0 5 25 0 5 0 25 5 25 25 5");
        @class(NavigationPeer);
        @signal[solution](type=inet::NavigationSolution);
}

// The scorer can see true mobility and receives estimates without feedback.
simple NavigationScorer extends SimpleModule
{
    parameters:
        double hiddenOffset @unit(m) = default(0m);
        double captureRadius @unit(m) = default(3m);
        @class(NavigationScorer);
}
