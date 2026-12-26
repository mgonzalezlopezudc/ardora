// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.mobility.static.StationaryMobility;

module AisTestEmitter
{
    submodules:
        mobility: StationaryMobility;
        radio: ScriptedAisRadio {
            parameters:
                mobilityModule = "^.^.^.mobility";
                radioMediumModule = "^.^.^.radioMedium";
        }
    connections allowunconnected:
}
