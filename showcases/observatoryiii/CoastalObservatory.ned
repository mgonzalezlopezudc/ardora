// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryiii;

import ardora.applications.observatoryfleet.*;

network CoastalObservatory
{
    parameters:
        int sites = default(32);
        int vehicles = default(2);
        int gateways = default(2);
        int docks = default(2);
        @display("bgb=920,480");
    submodules:
        manager: CoastalStudy { @display("p=70,65;i=block/control"); }
        satellite: SurveyEndpoint { @display("p=295,65;i=device/satellite"); }
        ground: SurveyEndpoint { @display("p=510,65;i=device/antennatower"); }
        shore: SurveyEndpoint { @display("p=820,65;i=device/server"); }
        gateway[gateways]: SurveyEndpoint { @display("p=190,170,row,160;i=device/accesspoint"); }
        dock[docks]: SurveyEndpoint { @display("p=580,170,row,100;i=block/plug"); }
        auv[vehicles]: SurveyEndpoint { @display("p=100,260,row,95;i=vehicle/ship"); }
        site[sites]: SurveyEndpoint { @display("p=55,360,m,16,54,65;i=block/sensor,is"); }
    connections allowunconnected:
}
