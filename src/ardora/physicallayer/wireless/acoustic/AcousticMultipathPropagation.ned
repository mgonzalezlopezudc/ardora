// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.physicallayer.wireless.acoustic;

import inet.physicallayer.wireless.common.base.packetlevel.PropagationBase;

// Constant sound speed, fixed endpoint poses, flat boundaries.
// The arrival encloses the direct ray and each nonzero reflected copy.
module AcousticMultipathPropagation extends PropagationBase
{
    parameters:
        propagationSpeed = default(1500mps);
        double surfaceZ @unit(m) = default(0m);
        double bottomDepth @unit(m);
        double surfacePower = default(0);
        double bottomPower = default(0);
        string replayFile = default(""); // Optional bounded, normalized measured-tap and phase excerpt.
        double replayStart @unit(s) = default(0s);
        double replayPeriod @unit(s) = default(1s);
        bool compensateReplayPhase = default(false); // Previous-window linear phase prediction.
        @class(AcousticMultipathPropagation);
        @display("i=ardora/block/ssp_propagation");
}
