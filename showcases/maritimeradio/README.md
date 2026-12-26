# Did the ship hear the reply?

A ship sends a routine call and gets no answer. Across the water the other
ship has already selected the working channel. In `LostReply`, the first
acknowledgement never reaches the calling operator. In `WrongAddress`, the
receiver hears a valid call intended for someone else. Inspect both ships
to tell the cases apart.

## Run the comparison

From the repository root, [build ARDORA](../../README.md#build-ardora) and run

```bash
source ./setenv
python3 showcases/maritimeradio/check.py
```

The checker needs a C++17 compiler and Python 3.11 or later. It compiles
[codec checks](check_codecs.cc) in a temporary directory, runs the
19 configurations in [omnetpp.ini](omnetpp.ini), tests two invalid
settings and prints the path to the saved simulation logs and scalars.
Use `--mode debug` after building
the debug libraries. Each configuration runs once, with seed set 1 and
a time limit of 620 s. To follow the packets in Qtenv, run

```bash
cd showcases/maritimeradio
ardora --release -u Qtenv -c LostReply -r 0
```

To compare another warning, change `*.shore.text` in `Navtex`. The
`Navdat` configuration inherits it. Keep the two transmitters on the same
schedule and increase `*.shore.interval` for longer notices. Overlapping
broadcasts are rejected. The paired experiment accepts uppercase letters,
digits, spaces and the punctuation `-?:().,=/+`. The sequence `NNNN` is
reserved for the NAVTEX trailer. The automated checks expect the original
texts and timing.

## Ship to ship on VHF channel 70

Digital Selective Calling (DSC) uses channel 70, at 156.525 MHz, to arrange
a conversation on a working channel. The call carries the two Maritime
Mobile Service Identities (MMSIs) and proposes channel 8. The simulation
ends the exchange at channel selection. Each arrow below represents a
complete 640-bit sequence at 1,200 bit/s followed by 20 µs of propagation.

```mermaid
sequenceDiagram
    participant A as Caller
    participant B as Callee
    A->>B: Routine request (RQ), propose 8
    B--xA: Positive reply (BQ) lost
    Note over B: Channel 8 selected locally
    Note over A: Wait five minutes after the request ends
    A->>B: Repeat RQ after channel access
    B->>A: BQ received
    Note over A: Channel 8 selected locally
```

| Configuration | What the receiver does | What the caller records |
|---|---|---|
| `Call` | Accepts and replies once | Channel 8 at 8.549 s |
| `ChannelBusy` | Receives the request four seconds later | Channel 8 at 12.549 s |
| `Unable` | Returns a negative reply with reason busy | One refusal, no retry |
| `LostReply` | Sends two positive replies | Channel 8 at 309.260 s |
| `NoReply` | Sends two positive replies | Both lost, retry budget exhausted |
| `WrongAddress` | Ignores two requests for another MMSI | No received reply |

The [codec](../../src/ardora/applications/maritimeradio/RoutineDscCodec.cc)
uses [ITU-R M.493-16](https://www.itu.int/rec/R-REC-M.493-16-202312-I/en),
Annex 1 §§1–10, Figure A1-1b and Tables A1-4.9.1 and A1-5. A 20-bit
alternating pattern precedes 62 ten-bit characters including phasing,
time-diversity copies and the error-check character. The sender starts
with a zero. The decoder accepts both alternating patterns permitted
by Annex 1 §3.4 and requires both copies of every repeated character
to match. The checks use separately assembled request and positive
reply sequences, reverse the starting polarity of the reply and flip
each of the 640 request bits individually. A receiver capable of
correcting errors from one good copy could recover more calls.

The [station](../../src/ardora/applications/maritimeradio/RoutineDsc.cc)
models manual ship-to-ship calls under
[ITU-R M.541-11](https://www.itu.int/rec/R-REC-M.541-11-202311-I/en),
Annex 2 §§2.3–2.4 and Annex 3 §§4.2–4.5. The six-second operator delay
is a scenario choice within the 5–270 s reply window. Both stations use
the routine wait from M.493-16 Annex 4 §3.1.8, modelled here as 200 ms
plus an independent uniform integer from 1 through 50 ms. An initial
busy interval delays access. A reply that cannot start within the window
is withheld. The caller waits five minutes after transmission, tries once
more, then stops. Any valid matching reply ends retries. Channel choices
8 and 72 are a small intership subset of the
[Radio Regulations, Appendix 18](https://www.itu.int/pub/R-REG-RR-2024).

## Shore to ship on medium frequency

In `Navtex` and `Navdat` the coast sends the same simulated warning
at 1 and 121 s. The NAVTEX text occupies 328 bytes and the NAVDAT
body occupies 362 bytes because their headings differ. The first signal reaches each ship at 1.001 s.
Vessel 0 is already listening. Vessel 1 joins at 1.2 s, misses the
beginning and must wait for the repeat.

| Configuration | First complete notice at vessel 0 | First complete notice at vessel 1 |
|---|---:|---:|
| `Navtex` | 64.521 s | 184.521 s |
| `Navdat` | 1.801 s | 121.801 s |
| `NavdatDrop` | 121.801 s | 121.801 s |

Vessel 0 suppresses the complete duplicate in the first two runs. In
`NavdatDrop`, it loses the second packet of the first file. A file header
alone never counts as delivery. In `NavdatBoundary` move the two entry
times to the first arriving bit and one picosecond later to reproduce
the same separation. The checker treats −1 as missing time.

* **NAVTEX at 518 kHz.** The [codec](../../src/ardora/applications/maritimeradio/CoastalNotice.cc)
  carries text with the ZCZC and NNNN markers and a four-character
  area, subject and serial identifier. The [IMO NAVTEX Manual,
  MSC.1/Circ.1403/Rev.2 §5.3.4](https://wwwcdn.imo.org/localresources/en/OurWork/Safety/Documents/Documents%20relevant%20to%20GMDSS/MSC.1-Circ.1403-Rev.2.pdf#page=20)
  protects subjects A, B, D and L. In `NavtexFilter`, `NavtexB`,
  `NavtexD` and `NavtexL` each protected subject passes even when
  selected for exclusion. The cases vary the subject code on a test
  payload to isolate filtering. Area exclusions still apply.
  `NavtexWeather` excludes subject E. Check each Qtenv receiver label
  or the event log for the effective exclusions. For instance, setting
  `excludedSubjects` to `LE` leaves only E excluded.
  `NavtexZero` prints serial 00
  even on repetition and despite exclusions. `NavtexCorrupt` damages
  the preamble. See [ITU-R M.540-2](https://www.itu.int/rec/R-REC-M.540-2-199006-I/en)
  Annex I §§1, 6 and Annex II §§2–8. The airtime estimate charges 10 s
  for phasing, 2 s for idle and 140 ms per character or case shift,
  derived from [ITU-R M.625-4](https://www.itu.int/rec/R-REC-M.625-4-201203-I/en)
  §§1.1–1.2 and 4.2. The warning takes 368 signals including framing
  and shifts. The packet carries printable text and controls. The model
  omits seven-unit waveform encoding, error correction and redundant shifts.
* **NAVDAT at 500 kHz.** The text file uses a 16-byte message head
  and fixed 320-byte packets. Each packet has 316 bytes available
  before padding. A 315-byte remainder needs two packets because
  padding adds a two-byte useful length. `NavdatCorrupt` damages the
  first packet and the orphan tail cannot complete the file.
  `NavdatSelective` addresses only vessel 1. See
  [ITU-R M.2010-3](https://www.itu.int/rec/R-REC-M.2010-3-202602-I/en)
  Annex 3 §4.1.11, Annex 4 §§1, 5.1 and 7, Annex 5 Figure 24 and
  Tables 27–28, and Annex 7 Table 29. Mode A at 10 kHz with 4-QAM
  and code rate 1/2 gives one packet per 400 ms frame. The profile uses
  safety priority and coastal warning subject 2. The Table 27 note
  distinguishes the authority's reference (`TEST-01`) from the server's
  daily message number (37). Read the reassembled body to see the
  subject, issuing authority, UTC date and minute and authority reference.
  ARDORA chooses four labelled ASCII lines separated by carriage return
  and line feed, followed by a blank line and the warning. The receiver
  preserves this text without requiring other producers to use the same
  layout.

  The sender starts packet IDs at zero, keeps toggle zero across repeats
  of this single file, counts packets including the
  head, writes lengths in network byte order and uses the specified
  16-bit polynomial with initial value zero, most significant bit first,
  no final XOR. These are explicit choices where the cited tables leave
  details open. Reassembly starts anew on the first flag with either
  toggle value. A changed toggle on a continuation discards the partial
  file even when both packet checksums pass. The model omits scheduling
  different files and checking toggle transitions across them. Duplicate
  suppression uses the number and text within this single-file experiment.

The [network](MaritimeRadio.ned) uses dedicated delay-only links, with
serialization charged at the transmitter. The 120 s period, coverage
entry, busy interval, loss and corruption schedules are experimental
inputs. The results describe these schedules and the selected payload
rates. They exclude antenna and sea-path effects, interference, modem
acquisition and channel coding performance. The NAVDAT service assumes
an available stream of data frames. It omits the physical superframe
scheduler, scans and other files competing for airtime. The simulations
cover routine calls and synthetic broadcasts only, with no voice,
distress procedures or equipment certification.
