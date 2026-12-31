# Active cleartext TCPCLv4 interoperability with HDTN

[The driver](verify_tcpcl_hdtn.py) runs the production ARDORA TCPCLv4
adapter against [NASA HDTN v3.0.0](https://github.com/nasa/HDTN/tree/7fbe90cdbe3c8c737efaacb5985f881f95fc7d2a).
All five cases passed in both release and debug at
[cf910fa2](https://github.com/mgonzalezlopezudc/ardora/commit/cf910fa25f646c829c824b60aebb12a8158161d4).
ARDORA connects from
`ipn:10.0` to HDTN's `ipn:11.0` and sends one 32-byte application
data unit (ADU) to `ipn:11.1`. The simulation relay copies bytes
between INET TCP and a local OS socket. HDTN handles the passive
TCPCL and BPv7 protocols. The driver uses an ephemeral destination
port over IPv4 loopback. The upstream HDTN induct listens on all
IPv4 addresses, including loopback.

Each receive segment limit is exercised with both the default
writer and a writer configured for at most 11 bytes per submission
with a 1 ms simulated interval. The 76-byte encoded bundle requires
three segments under the 32-byte receive limit and five under the
16-byte limit. ARDORA records one bundle admission, one established
TCPCL session, the expected segment count, one acknowledged
transfer and one completed session termination. ARDORA advances
through the segments only after receiving the matching transfer
ID, flags and cumulative length. HDTN independently reports one
BPv7 bundle and one 32-byte ADU with zero duplicates.

Changing the HDTN application endpoint to `ipn:11.2` keeps the
TCPCL node ID and bundle destination fixed. The same three-segment
transfer is acknowledged, while HDTN logs a destination mismatch
and reports zero bundles and zero ADUs received by the application.
This control distinguishes transport acknowledgement from successful
local delivery.

The evidence covers ARDORA's active cleartext role, TCPCLv4 receive
segment negotiation and acknowledgements, and one BPv7 application
delivery profile. The sink reports delivery counts and lengths.
The [TLS peer driver](verify_tcpcl_tls_peer.py) separately compares
the exact encoded bytes and cumulative acknowledgement fields.
[RFC 9174 §§4.5, 5.2 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.5).

## Reproduce

Build the ARDORA and INET libraries in each selected mode. The same
HDTN binary served both builds. Its SHA-256 digest was
`bad63ea13430c36424123f04af9706a98140a4f03f4373edd504b2d1cfa73667`.
The build used unmodified v3.0.0 sources, Boost 1.83 and OpenSSL,
with the web interface, BPSec and hardware acceleration disabled.
The local linker used the versioned ICU 78 libraries. A rebuild with
different dependencies can produce a different binary digest.

Supply the executable `bpsink-async` from the pinned HDTN source and make
its runtime libraries available. From the ARDORA checkout, use a
Python 3 environment with `cryptography` installed for the shared
relay builder. Set `HDTN_SINK` to the path of that executable.

```sh
source ./setenv
uv run --with cryptography python3 -B doc/project/evidence/model/dtn/verify_tcpcl_hdtn.py \
    --mode debug --timeout 90 --hdtn-sink "$HDTN_SINK"
uv run --with cryptography python3 -B doc/project/evidence/model/dtn/verify_tcpcl_hdtn.py \
    --mode release --timeout 90 --hdtn-sink "$HDTN_SINK"
```

Each invocation retains the generated relay, HDTN configuration, commands,
process logs and ARDORA scalars in a fresh directory under `out/tcpcl-hdtn`.
