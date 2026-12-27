# U39 · Read and change a station interval with CoAP requests

The [adapter](management.py) turns a short capture of Constrained
Application Protocol (CoAP) requests into one buoy's local command
script. In the [replay](test_management.py), a read reports 5,000 ms,
a write requests 2,000 ms, the station refuses a write to read-only
status and the final read reports 2,000 ms. The agent applies one
change. Acquisitions occur at 0, 5, 10, 12, 14, 16, 18 and 20 s.

## Reproduce the exchange

From the repository root, convert two UDP payloads given in hexadecimal
and then run the full exchange in both simulation modes.

```sh
source ./setenv
cd showcases/livingocean
python3 management.py 4201fffeaabbb6737461747573 4203ffff0011bb696e74657276616c2d6d7310ff32303030
MODE=release python3 test_management.py -v
MODE=debug python3 test_management.py -v
```

The example prints `1 1 0  2 2 2000`. Each triple supplies the operation,
local transaction number and interval in milliseconds for
[OceanManager](../../src/ardora/applications/maritime/OceanManager.cc).
The four tests passed per mode on the local changes over ARDORA
`a10da33c` with INET `d32fbda9`. Without MODE the three wire tests run
and simulation is skipped. Literal expected bytes check both encodings.
The simulation overrides only the command list in Control run 0 and
checks the manager's received replies and sensor's acquisition log.

| Local resource and method | OC v1 command | Expected agent reply |
|---|---|---|
| GET /status | 1, value zero | 4 with current interval |
| PUT /interval-ms | 2, requested interval | 5 with pending interval if accepted |
| PUT /status | 8, attempted value | 6 with zero, refused |

## Wire boundaries

[RFC 7252 §§3–3.2](https://www.rfc-editor.org/rfc/rfc7252#section-3)
defines the header, token and option fields. This offline subset accepts
version 1 Confirmable messages with 0–8 token bytes. The two
[methods](https://www.rfc-editor.org/rfc/rfc7252#section-5.8) use codes
1 and 3. Only one [Uri-Path option](https://www.rfc-editor.org/rfc/rfc7252#section-5.10)
is allowed. For example, `bb` advances the option number from 0 to 11
and gives an 11-byte path. PUT requires Content-Format 12 with
[text/plain UTF-8 code 0](https://www.rfc-editor.org/rfc/rfc7252#section-12.3).
Thus `10 ff 32 30 30 30` encodes an empty unsigned zero, payload marker
and decimal 2000. One or two zero bytes are also valid format values.
Local policy accepts 1–3,600,000 ms in one to seven ASCII digits.

Use a single source and destination within one
[exchange lifetime](https://www.rfc-editor.org/rfc/rfc7252#section-4.5).
Exact retransmissions disappear before command generation, including
ones after another command. Conflicting reuse of a message ID rejects
the trace. The 16-bit message IDs may wrap. The local 32-bit transaction
IDs increase from one for a fresh agent. The token stays on the CoAP
side. The converter discards capture timing. Control schedules the
commands three seconds apart, starting at 3.5 s. Only
[OC v1](README.md#control-the-station-remotely) crosses the acoustic
link. No live CoAP endpoint, acknowledgements, response translation,
authentication, discovery or observation service is provided.

## ISO scope

[ISO/IEC 30142-2:2022](https://www.iso.org/standard/85500.html)
addresses underwater management information bases. The public
[preview, §5.3, printed page 9](https://cdn.standards.iteh.ai/samples/85500/3e0a4aeee55e43b687f4ccfd894c4f3b/ISO-IEC-30142-2-2022.pdf#page=11)
supports a conceptual manager and agent comparison for reads and
writes. Section 5.4 describes the object hierarchy. The preview ends
before §7's object definitions. All resource names, permissions and
command numbers here are local. ISO object identifiers, tables, traps
and protocol conformity remain outside this comparison.
