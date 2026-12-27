// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.showcases.observatoryfleet;

import ardora.applications.observatoryfleet.*;

network ObservatoryFleet
{
    parameters:
        int sites = default(128); // Per array.
        int days = default(30);
        int trial = default(0);
        bool adaptive = default(true);
        bool recover = default(true);
        bool faults = default(true);
        @display("bgb=920,455;bgg=0");
        @figure[sky](type=rectangle; pos=0,0; size=920,135; fillColor=#f1f7fc; lineOpacity=0; zIndex=-3);
        @figure[sea](type=rectangle; pos=0,135; size=920,180; fillColor=#c8e8f7; lineOpacity=0; zIndex=-3);
        @figure[deep](type=rectangle; pos=0,315; size=920,140; fillColor=#9acde5; lineOpacity=0; zIndex=-3);
        @figure[title](type=text; pos=18,14; text="COASTAL OBSERVATORY  /  30 DAYS"; font=Arial,12,bold; color=#123654);
        @figure[gates](type=text; pos=18,42; text="Two buoys and satellite backup"; font=Arial,10; color=#26597a);
        @figure[fleet](type=text; pos=18,146; text="SURVEY FLEET"; font=Arial,10,bold; color=#123654);
        @figure[arrays](type=text; pos=18,325; text="SEABED ARRAYS"; font=Arial,10,bold; color=#123654);
    submodules:
        dock: DispatchDock {
            recover = parent.recover;
            faults = parent.faults;
            @display("p=820,242;i=ardora/detailed/anchor");
        }
        array[4]: SeabedArray {
            sites = parent.sites;
            adaptive = parent.adaptive;
            @display("p=110,402,row,201;i=ardora/detailed/sensor");
        }
        auv[4]: SurveyVehicle {
            @display("p=100,240,row,180;i=ardora/detailed/auv");
        }
        gateway[2]: FleetGateway {
            recover = parent.recover;
            faults = parent.faults;
            @display("p=354,95,row,188;i=ardora/detailed/buoy");
        }
        shore: WatchStation {
            sites = parent.sites;
            days = parent.days;
            @display("p=800,83;i=ardora/detailed/shore");
        }
}
