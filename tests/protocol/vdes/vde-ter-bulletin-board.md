# Terrestrial bulletin-board discovery

A shore station with `enableTer` sends its configured lower-leg simplex map as a 117-byte bulletin-board payload. It uses Link ID 11 on its configured bulletin leg and the next four consecutive BBSC opportunities. The default first position is the last BBSC position of the frame. The first, two intermediate and final fragments carry 38, 39, 39 and one payload byte.

```mermaid
sequenceDiagram
    participant Shore
    participant Ship
    Shore->>Ship: Frame F, BBSC 2, Message 20
    Shore->>Ship: Frame F+1, BBSC 0, Message 21
    Shore->>Ship: Frame F+1, BBSC 1, Message 21
    Shore->>Ship: Frame F+1, BBSC 2, Message 22
    Ship->>Ship: Evaluate version at frame F+2 if valid
```

The ship keys partial boards by source, controller and version. Fragments must use the same leg, the expected number and the next designated opportunity. The board becomes eligible one terrestrial frame after the first frame when it is both complete and valid. Lower numerical priority wins, with start time and reception time breaking ties. Expiry revokes the active board immediately. The next terrestrial frame boundary can select a retained predecessor. The ship also checks its current position and the bulletin's mobile Tx flag.

The service-area coordinates are signed tenths of arcminutes with inclusive bounds. A west bound greater than the east bound crosses the antimeridian. For an operational shore, choose a scenario UTC epoch from 2000 onward or configure an explicit encodable bulletin start.

## Acquisition on either channel

[M20922VdeTerTbbChannels](M20922VdeTerTbbChannels.test) checks the mobile
listening recommendation in M.2092-2 A4-4.13. In each run a scripted radio
is the only bulletin source. The probe checks the four transmitted messages
(20, 21, 21, 22), their source, Link ID 11 and the actual 25 kHz band.

Two named controls submit a Link ID 17 short-data frame in the 25 kHz
band on each channel. The radio medium rejects the bandwidth. Two more
controls verify that encoding rejects short data on Link ID 11 and a
bulletin on Link ID 17. These failures precede reception. They establish
no receiver behavior for a malformed frame that reaches the antenna.

The separate [reception fixture](M20922VdeTerPhyReception.test) injects
the same valid Link ID 17 data bytes at the receive indication boundary.
Both bulletin frequencies must reject them. The data frequency must
deliver them. This isolates receiver filtering from transmitter checks
and does not simulate a malformed waveform.

| Run | Only bulletin channel | Center frequency | Expected active version at 5 s |
|---|---|---|---|
| 0 | 1024, lower | 157.200 MHz | 10 |
| 1 | 2024, upper | 161.800 MHz | 11 |

At 3 s the board is complete but the ship must still have no active board
or mobile permission. At 5 s the ship must have selected the expected
version and enabled transmission. Both boards describe the same controlled
simplex data map. After the application submits six bytes at 6 s, the probe
requires one successful Message 93 on the 157.2375 MHz random access
channel. This distinguishes the bulletin frequency from the data frequency.
The runs exercise acquisition in isolation. Simultaneous announcements
and continuous receiver operation are outside this comparison.

## Bulletin verification

Set `*.ship.terMac.trustedBulletinCertificateFile` to a PEM X.509 certificate
to require a valid signature on every board, including the first one.
The ship checks the last six bytes of the certificate signature against
the received fingerprint and verifies the 64-byte P-256 signature with
SHA-256 before caching the board. The scenario directly trusts one
certificate. It does not model certificate chains, expiry or revocation.

M.2092-2 A4-4.15 specifies the verification behavior. For this simulation,
the signed bytes are the source ID (4 bytes), controller ID (1 byte) and
version (2 bytes) in network order, followed by Table 43 fields 1–7 exactly
as received. This byte layout is an ARDORA assumption. The shore generator
continues to emit unsigned boards. Without a configured certificate, the
ship accepts only boards with both authentication fields entirely zero.

Reception runs 6–8 compare no update, an unsigned update and an untrusted
claim. Runs 9–12 start with a verified board. A valid update disables mobile
transmission. A damaged signature, an unsigned update or a changed version
leaves version 1 active and allows one mobile burst, as in the no-update
control. The probe checks the `bulletinVerification` signal, selected board,
permission, request outcome and radio transmission.

Runs 13–20 use a second certificate. Independently packed Table 43
fields were signed with Python `cryptography` using ECDSA and SHA-256,
then each integer was encoded in 32 bytes, most significant byte first.
The fixture stores only the public certificate and fixed signatures.
The last fragment contains one byte for simplex, four for sharing
simplex and 29 for duplex. Changing the lifetime or the upper-channel
short-data limit after signing preserves a valid frame checksum but
causes the ship to retain the old board. The [wrong-curve test](M20922VdeTerTbbWrongCurve.test)
requires the specific configuration error for a secp256k1 certificate.

| Fixture | Observed behavior in OMNeT++ 6.5 debug |
|---|---|
| `M20922VdeTerTbbEncoding.test` | Independent 117-byte vector with a custom selection interval, short-data limit, service area and authentication bytes. An unsupported frame size and logical-channel repeat are rejected. |
| `M20922VdeTerTbbReception.test` | Cross-frame reception, each missing intermediate considered separately, malformed fragment count and length, unsupported map, and recovery with a new start of the same version. Real received versions exercise delayed eligibility, priority, mobile Tx disabled, immediate expiry and subsequent predecessor fallback. |
| `M20922VdeTerServiceArea.test` | Motion across the defined service edge revokes eligibility. Actual AIS RF at a scheduled shore BBSC opportunity prevents the overlapping bulletin burst. A ship's first configured ASM slot overlaps a BBSC receive window, and the broadcast uses the later disjoint slot. |
| `VdeTerMotionProvider.test` | A stationary ship uses a separate position provider for terrestrial VDE. The provider reports the eastern boundary at 4.9 s and loses its fix at 5 s. At 5.5 s the ship has no active bulletin or mobile transmit permission. |

The three C9 PHY and slot-map fixtures also passed in the same debug build.
