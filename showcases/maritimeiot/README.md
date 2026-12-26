# How quickly does a buoy learn that the water warmed?

At 5 s the temperature changes from 12 to 14 °C. With MIoT polling,
the buoy learns this at 7.485 s. With a subscription, it learns at
5.253 s. If noise masks the first update, the subscription delivers it
at 7.690 s. These three runs carry the same binary measurement pack over
the same 150 m acoustic link.

## Run the comparison

ARDORA runs independently of [MIoT](https://github.com/mgonzalezlopezudc/MIoT).
To run the UDP control, build ARDORA and run from its root.

```bash
source ./setenv
ardora --release -u Cmdenv -f showcases/maritimeiot/omnetpp.ini -c Udp -r 0
```

For all ten runs, follow the [pinned MIoT setup](../../README.md#optional-miot-integration)
or use an existing checkout with CoAP and the SenML codec. Build MIoT
against the same INET 4.8.0 and OMNeT++ 6.5.0 installation and in the
same mode as ARDORA. The default checkout
location is `../MIoT`. Override it by exporting an absolute `MIOT_ROOT`.

```bash
export MIOT_ROOT="$(cd ../MIoT && pwd)"
make -C "$MIOT_ROOT" -j4 MODE=release INET_ROOT="$INET_ROOT"
python3 tests/maritime/acoustic_services.py --suite miot
```

The checker builds the adapter under `out/miot-adapter` and verifies
ten runs, including the independent UDP control. It prints the
directory containing each run's commands, log and measurements. Add
`--mode debug` after building all three libraries in debug mode.

**SenML dependency.** The binary runs use the standalone codec in
[MIoT revision 8c51977](https://github.com/mgonzalezlopezudc/MIoT/tree/8c5197740592a0ff934bd595321b42ea24a3d496).
The adapter checks for `src/miot/applications/lwm2m/Senml.h` and both
`encodeSenml` and `decodeSenml` in the built library. With an older CoAP
checkout lacking that header, run the six UDP and text cases below.

```bash
python3 tests/maritime/acoustic_services.py --suite miot --text-only
```

Each invocation rebuilds the adapter for the selected checkout. If the
library has unresolved dependencies or its headers declare a missing
codec, rebuild MIoT before retrying.

To run just one experiment from the ARDORA root, select the build mode
before `--miot`. The latter loads MIoT and its NED types for that process
only. The separate adapter supplies the resource and decodes the reports.

```bash
MODE=release integrations/miot/build
ardora --release --miot -l "$ARDORA_ROOT/out/miot-adapter/ArdoraMIoT" \
    -u Cmdenv -f integrations/miot/experiments.ini -c Observe -r 0
```

## Read the results

The [trace](temperature.csv) holds three samples at 0, 5 and 9 s. The
sensor and buoy are INET hosts with ARDORA half-duplex acoustic interfaces.
The simulated sound speed of 1,500 m/s contributes 100 ms per crossing.
Polling starts at 1 s and repeats every 3 s. A subscription starts at 1 s
and the server sends updates only when a new sample appears.

| Run 0, seed 0 | CoAP bytes sent by both endpoints | Age at first acceptance of 14 °C | Time displaying an old value |
| --- | ---: | ---: | ---: |
| Poll | 244 | 2.472 s | 3.944 s |
| Observe | 129 | 0.240 s | 0.480 s |
| Loss | 164 | 2.678 s | 2.918 s |
| SenmlPoll | 411 | 2.485 s | 3.971 s |
| SenmlObserve | 225 | 0.253 s | 0.505 s |
| SenmlLoss | 291 | 2.690 s | 2.943 s |
| SenmlDelayed | 291 | 2.690 s | 4.443 s |

The last column adds the intervals from each change at 5 and 9 s to its
first acceptance. The initial reading has already arrived by 5 s. Divide
the total bytes by two to get the cost per change, including setup.
In `SenmlDelayed`, the [sensor trace](delayed.csv) makes the 9 s sample
available to the server at 10.5 s. The payload retains 9 s. The two
loss runs with SenML therefore spend the same bytes and differ by exactly
1.5 s of stale information. This delay occurs before transmission.

Each pair uses MIoT's [CoAP](https://www.rfc-editor.org/rfc/rfc7252.html)
and [Observe](https://www.rfc-editor.org/rfc/rfc7641.html). The loss runs
apply a synthetic noise increase from 5.09 to 5.30 s. Check the server's
`retransmission:sum` for one retry and the buoy's `waterTemperature`
vector for 12, 14 and 13 °C. The totals include requests, registration,
acknowledgements, repeated reads and retries. They exclude UDP, IPv4 and
acoustic framing. The ARDORA UDP control sends three unique observations
without polling or acknowledgements.

Two additional cases inspect the initial response. In `ObserveFallback`,
the server returns 12 °C once without the Observe option. The buoy
accepts the reading and receives no further notifications. In
`UnsupportedFormat`, the buoy asks the text resource for JSON and
receives 4.06 Not Acceptable. MIoT counts this as a completed exchange.
The adapter records one `notAcceptable` response and zero readings.

The text body is a timestamp in milliseconds followed by a comma and
temperature in integer degrees Celsius. The [SenML](https://www.rfc-editor.org/rfc/rfc8428.html)
CBOR profile uses content format 112 and two application-defined names.
`s1/32769/0/1` holds the temperature and `s1/32769/0/2` holds the original
simulation time in milliseconds. The latter is a separate measurement
because this MIoT codec supports absolute names and integer values.
The adapter accepts 0 to 100 °C and timestamps up to 2,147,483,647 ms.
The examples provide no LwM2M registration or standardized temperature
object. Signal delay, noise, data rate, energy and sample timing are
experiment choices. Changing the polling phase can change the ranking.
