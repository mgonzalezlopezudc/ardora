// SPDX-License-Identifier: LGPL-3.0-or-later
package ardora.applications.nativeobservatory;

// A contact has a vehicle, a gateway radio and a square grid of instruments.
simple NativeContact
{
    parameters:
        int station; // 0 vehicle, 1 gateway radio, remaining stations in row order.
        int vehicle;
        int vehicles;
        int side;
        bool muteAnchor = default(false);
        string peerBytes = default(""); // Hexadecimal input from an independent encoder.
        @class(NativeContact);
    gates:
        input payloadIn;
        output payloadOut;
        input groupIn;
        output groupOut;
        output uplink @allowUnconnected;
}

// Receive the vehicle batch at a shared gateway or at shore.
simple Landing
{
    parameters:
        int gateway = default(0); // Zero denotes shore.
        @class(Landing);
    gates:
        input in[];
        output out @allowUnconnected;
}
