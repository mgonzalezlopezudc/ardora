// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceantransfer;

import inet.common.SimpleModule;

// Connect a continuously receiving low-power radio to in. One byte carries the wake address.
simple AddressWakeController extends SimpleModule
{
    parameters:
        string radioModule; // Dedicated main receiver initially asleep
        int address; // Unsigned byte
        double awakeDuration @unit(s); // From command to sleep, longer than switching time
        @class(AddressWakeController);
        @signal[wake](type=long);
        @statistic[wake](record=count,vector);
    gates:
        input in;
}

// Dedicated generator and switchable constant load sharing one INET bounded store.
simple HarvestController extends SimpleModule
{
    parameters:
        string storageModule; // Path to SimpleEpEnergyStorage
        string inputTrace; // Increasing absolute time and nonnegative electrical power pairs starting at zero
        double activeLoad @unit(W); // Nonnegative, off-state load is zero
        double shutdown @unit(J); // Positive, below restart
        double restart @unit(J); // At most the storage capacity
        @class(HarvestController);
        @signal[powerConsumptionChanged](type=double);
        @signal[powerGenerationChanged](type=double);
        @signal[powered](type=bool);
        @statistic[powered](record=vector);
        @signal[spill](type=double);
        @statistic[spill](record=vector; unit=J);
}
