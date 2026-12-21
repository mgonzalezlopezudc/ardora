// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.showcases.maritimegateway;

import ardora.mobility.single.MarineTraceMobility;

// Replays the survey track in the chart's scene coordinates.
//
simple ChartedSurveyMobility extends MarineTraceMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene x coordinate in metres along the replayed track.
        @statistic[positionY](source=yCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene y coordinate in metres along the replayed track.
        @statistic[positionZ](source=zCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene altitude in metres along the replayed track.
}
