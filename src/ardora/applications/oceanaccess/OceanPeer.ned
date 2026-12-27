// SPDX-License-Identifier: LGPL-3.0-or-later

package ardora.applications.oceanaccess;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Single-trial, one-hop UDP peer on wlan0. Instantiate a concrete subtype.
// Id zero is reserved for broadcast.
simple OceanPeer extends SimpleModule like IApp
{
    parameters:
        int nodeId; // Unique station number in 1..255.
        @lifecycleSupport;
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
