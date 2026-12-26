# Did the ship hear that the buoy was back?

At 120 s the port publishes a warning about a displaced buoy. At 280 s the
port cancels it. When a ship passes from one terrestrial VHF data exchange
(VDE) station to the next, it can miss the cancellation. At the end of
`Passage` the ship still shows the warning. In `Recovery` it obtains the
cancellation through the second station.

## Reproduce the comparison

From the ARDORA root with the release library built, run

```bash
source ./setenv
python3 showcases/maritimeservices/check.py --mode release
```

The checker prints a fresh directory containing a log and scalar file for
each run. Use `--mode debug` with the debug libraries. To inspect the ship
in Qtenv, run the following in the same shell and open `ship.terApp`.

```bash
cd showcases/maritimeservices
ardora --release -u Qtenv -c Recovery -r 0
```

The exercise uses synthetic positions, identities and notices. No data here
is suitable for navigation.

## Follow the warning across the boundary

The synthetic clock starts on 14 June 2026 at 08:02 UTC. Read the
publication times in [issue.gml](issue.gml) and [cancel.gml](cancel.gml).
A western station sends the issue immediately. It queues the cancellation
for a later transmission while the vessel crosses the overlap. Both shore
stations use separate bulletin frames and allocation lanes. Each requested
dataset travels as one addressed VDE segment. The existing MAC fragments
it, schedules bursts and checks acknowledgements.

| Configuration | What changes | Ship accepts the cancellation | Time with an obsolete warning |
|---|---|---:|---:|
| `Earlier` | West submits the cancellation at 385 s | 388.213 s | 108.213 s |
| `Passage` | West submits it at 386 s | Still missing at 720 s | 440 s through the end of the run |
| `Recovery` | The ship also queries east at 470 s | 479.466 s | 199.466 s |
| `Replay` | East repeats the cancellation and then the original issue | 479.466 s | 199.466 s |

These are seed-set 0, run 0 observations. All four ships accept the issue
at 123.893 s. In the first two runs, the one-second change moves the
transfer to a later radio opportunity. Enable `**.terMac.cmdenv-log-level =
info` to see fragment attempts. In `Passage`, west gets `VDE_NO_ACK` for
request 2, and the receiving application records only one dataset.
The ship's `secondsWithWarning` also includes the time the warning was
valid. The checker uses the port's publication times independently to
measure missing and stale information.

In `Recovery` the ship sends the exercise request `ARDORA GET S124` in
acknowledged VDE short data. East replies with its configured `latestFile`
over its own VDE allocation. The time of the query, the station to ask and
the provider's file are scenario inputs. The application does not discover
providers or transfer a radio grant across cells. Station selection still
depends on the ship's decoded bulletins and position.

The receiving register tracks the issuing agency, series, warning type,
year and number independently of the radio sender. It keeps cancelled
identities even when the cancellation arrives first. `CancellationFirst`
checks that delayed delivery of the original cannot reinstate it. In
`Outside` the ship accepts a different named area and therefore excludes
all four received datasets. This is a general-area name comparison.
The model does not evaluate polygons along a route.

### Evidence and limits

The two original GML exercises follow the [IHO S-124 Edition 2.0.0
product specification](https://registry.iho.int/productspec/view.do?category=product_ID&domainS=ALL&idx=218&product_ID=S-124&statusS=5),
Table 8-1. One has a preamble and a warning part, the other a new preamble
and a cancellation reference to the earlier identifier. They pass the
[IHO XSD, build 20250729](https://schemas.s100dev.net/schemas/S124/index.html).
To repeat this validation, pass `--schema /path/to/124_2.0.0.xsd` to the
checker with `lxml` installed and the XSD imports resolved locally. Keep
the schema's S-100 GML profile, base, XLink and XML imports together, with
relative locations or a local XML catalogue.

The runtime parser accepts the exercise element names and namespace
prefixes. It checks the supported links and fields, with one preamble and
one part or cancellation. It does not validate arbitrary datasets,
exchange sets, digital signatures, self-cancellation dates or in-force
bulletins. The VDE mapping, file selection and Qtenv display are ARDORA
choices.

The checker pads an issue with XML whitespace to exactly 65,535 bytes,
allows 180 s for the transfer, and checks delivery. It rejects a
65,536-byte segment and a broken cancellation link.

## Has the route been opened?

Run `Routes` and `NoReceipt` on the same VDE network. West uploads a
synthetic two-waypoint route, edition 2, then sends the older edition 1.
The ship resolves references in sailing order even though the destination
appears first in the file. It retains edition 2, ending at 43.363° N,
8.394° W. A missing waypoint reference causes the negative run to fail.

In both runs the radio confirms two transfers. With `acknowledgeOpened`
enabled, west also receives two application responses. Both editions were
parsed, only one was installed. An opened response grants no clearance
and changes no vessel trajectory.

The [IEC 63173-1 route exchange scope](https://webstore.iec.ch/en/publication/32931)
and a [public S-421 test document](https://github.com/philliphoff/EncDotNet.S100/blob/efc2c05f4729c9a34c5f3c132c89f62e56cd1440/tests/datasets/S421/RTE-TEST-GBASIC.s421.gml)
inform the waypoint subset. The exercise carries an ARDORA `Upload` envelope
and returns `OPENED` with the upload ID over short data. The distinction
between uploading, acknowledging and giving an operational response comes
from [IALA's service design, sections 6.1 and 7.4](https://www.iala.int/content/uploads/2024/05/C80-10.5.4-Service-design-for-VTS-traffic-clearance-service-using-SECOM.pdf).
The exercise omits full route metadata, legs and schedules, as well as
[SECOM](https://webstore.iec.ch/en/publication/64543) REST transport,
discovery and security. It cannot establish IEC interoperability.

## Where did the extra half second go?

`Bridge` connects the AIS recorder of ship 0 to a simulated Ethernet
adapter, switch and two consoles. No live network interface is needed.
The recorder emits 50 received AIS sentences. Both consoles consume 50.
Mean age from local sentence creation to display is 19.268 µs on console
0 and 500.019268 ms on console 1. The second console waits 500 ms after
UDP reception. The simulator carries the creation timestamp as a tag
outside the wire bytes. A multipart report contributes multiple sentences.

This [IEC 61162-450](https://webstore.iec.ch/en/publication/72731)
experiment models a single source tag, the NUL-terminated `UdPbC` header
and a checksummed `!AIVDM` sentence per UDP multicast datagram. The framing
reference is the [public WECDIS interface description, pp. 50–51](https://www.difesa.it/SGD-DNA/Staff/DT/NAVARM/Documents/BANDI%202022/G%20371/7_Allegato_E_A15_M19128_01_1012TR_Rev_01_00_RS_WECDIS.pdf#page=50).
The group, port and source identifier are exercise choices. Receivers
check the header, source tag and sentence checksum. The profile omits
equipment discovery, redundancy and general tag processing. INET logs
that hosts skip multicast forwarding. Local consumption is checked at
each application independently.
