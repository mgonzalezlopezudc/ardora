// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.observatoryfleet;

simple SurveyEndpoint
{
    gates:
        input in @directIn;
}

simple CoastalStudy
{
    parameters:
        int trial = default(0);
        int hours = default(24);
        int route = default(0);
        string policy = default("auction");
        string sampling = default("threshold");
        string scenario = default("faults");
        string bearer = default("auto");
        string outputPath;
        bool detailed = default(false);
        bool fast = default(false);
        double loss = default(0);
        double overhead = default(0);
        double delay = default(0);
        double energy = default(1);
}
