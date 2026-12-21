// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.node.janusper;

import ardora.node.janus.JanusNode;

// Half-duplex baseline JANUS node for a dedicated AcousticPerMedium.
module JanusPerNode extends JanusNode
{
    parameters:
        radio.typename = default("JanusPerRadio");
}
