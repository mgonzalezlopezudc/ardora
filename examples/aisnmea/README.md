# Live AIS NMEA output

The chart is blank. The ship’s receiver says it decoded a position report.
Before you touch the radio settings, look for the sentence in the output
file.

ARDORA sends the same sentences to a UDP socket. Match the file to the live
listener’s log to see where the two accounts diverge.

`AisNmeaRecorder` turns a decoded Automatic Identification System (AIS)
message into one or more lines of NMEA 0183 text. Marine instruments use this
format to exchange reports. `AisNmeaUdpApp` sends one line per datagram.
Reassemble all the lines of a long message before counting it on the chart.

## Listening on the loopback interface

Follow the [Linux build instructions](../../README.md#build-and-run-on-linux)
through the debug build. Use an INET installation with
[`NetworkEmulationSupport`](../../COMPATIBILITY.md#choose-inet-features) enabled.
Bind a UDP listener to 127.0.0.1:40001 and run this command from `examples/aisnmea`.

```sh
ardora --debug -u Cmdenv -c LoopbackNmea -r 0
```

Each datagram contains one CRLF-terminated NMEA sentence received by the selected ship. The recorder also writes the sentences to `nmea.txt`. Set distinct local and destination ports for independent bridges. The real-time scheduler requires nanosecond or finer simulation resolution. UDP delivery is best effort.

Run the short loopback checks with `python3 -m unittest discover -s examples/aisnmea -p 'test_nmea_live.py'` from the repository root. On Linux, install `strace` to check that invalid configurations fail before binding and that `LoopbackStop` closes the bound socket before the simulation finishes. The recorder keeps writing after the UDP export stops at 0.18 s.

The explicit multipart check runs a 130-second real-time simulation and requires pyais 3.3.1:

```sh
AIS_NMEA_MULTIPART=1 python3 -m unittest discover -s examples/aisnmea -p 'test_nmea_live.py' -k multipart
```

## Optional OpenCPN display check

In OpenCPN, add a network connection for NMEA 0183 with UDP input on port
40001 and checksum checking enabled. Keep the output disabled. Center the
chart near 52° N, 4.5° E and enable AIS targets. Start OpenCPN's listener
before running the example from this directory.

```sh
ardora --debug -u Cmdenv -c LoopbackMultipart -r 0
```

In the AIS target list, expect the base station `001234500` and two Class B
vessels, `244001002` and `244001003`. Open the chart and verify that it
plots the base station and both vessels. The simulated receiving vessel
does not transmit its own reports through this recorder.
