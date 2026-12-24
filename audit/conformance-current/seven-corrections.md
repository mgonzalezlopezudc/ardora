# Seven conformance corrections and independent reassessment

**Five requirements have direct evidence within the tested profiles.**
B20 still needs a simultaneous deletion check in the live Bundle Protocol
Agent. V55 still needs evidence of terrestrial service protection under
representative operating conditions. The [previous review](seven-partial.md)
records the starting observations at `a1acd57a`.

| ID | Result | Decisive observation |
|---|---|---|
| A47 | Covered | All 160 isolated same-channel departures meet the announced slot. Previously 35 were late. |
| V24 | Covered | All five preconfigured uplink types decode and encode independently on Link 20. Previously none decoded. |
| V22 | Covered | Both stations output seven permitted AIS types. An enabled relay repeats Messages 8 and 26 and clears the latter's state. |
| B20 | Partial | Two constraints block release of the same fragment in the store. Live forwarding and reassembly checks still use separate paths. |
| V64 | Covered | The ship radio resolves four overlapping Link 32 preambles with distinct arrival times. |
| A09 | Covered | Actual data-phase samples agree with independent Gaussian integration for two complete AIS frames. |
| V55 | Partial | Measured scalar power and the modeled spectrum place a case inside the mask even though all 89 terrestrial frames are lost. |

## A47 · Keep the advertised slot

In ITU-R M.1371-6 §A2-3.3.7.3.2, Table 20, code 5 extends the transmitted
increment by 8,192 slots. A ship reporting every three minutes alternates
channels. Its next transmission on the same channel is about six minutes
away. The intervening report can be late within its own selection window.

The Class A planner only used an announced wake-up time for intervals
through 30 seconds. At three minutes the intervening report could move
the planning time past the advertised slot. The planner now honors a
future announcement for Class A at longer intervals too. Assigned access,
migration and the Class B condition keep their separate rules.

[Fixture 117](../../tests/protocol/ais/M13716AisClassAReporting.test)
runs 0–36 as regular regressions. It recovers the 19 state bits from
the radio levels after checking the checksum. It compares each testable
announcement with the next actual transmission on that carrier. The
32-seed comparison uses runs 5–36 only, five comparisons per seed.
The other runs preserve the shore observation and the earlier individual
seeds. The one-tick allowance accounts for rounding on the simulation grid.
The final two reports in each run lack a successor inside the window.
The result applies to autonomous anchored traffic with no competing station
in the sweep.

## V24 · Preserve the five data octets

ITU-R M.2092-2 Table 65 assigns types 24–28 to the random access channel.
Section A5-3.5.4 selects Link 20 by default. In Table 88 the type selects
a destination configured at the satellite. All five bytes following the
source identifier are data. In type 23 the first four would be an address.

The link filter and message dispatcher omitted all five types. A dedicated
ten-byte message now carries the type, four-byte source identifier and
five data bytes. The serializer checks the source, type and length.
[Fixture 263](../../tests/protocol/vdes/M20922VdeSatModes.test) builds
the wire input including its short checksum, verifies each decoded field
and constructs a separate object for encoding. The payload includes
`0x23` between ordinary data bytes to detect accidental padding removal.
This closes the packing comparison together with the existing terrestrial
and satellite vectors. It establishes no destination routing or channel
access behavior for preconfigured services.

## V22 · Repeat and present encapsulated messages

The ASM receive path previously narrowed every decoded Message 0 to AIS
Message 8. It now accepts the seven types in ITU-R M.2092-2 §A3-7.3
and Table 26. AIS Messages 21, 25 and 26 preserve their logical body bits
after the common header. The new representation checks the transport
envelope and leaves application interpretation to consumers.

The MAC emits `encapsulatedVdm` synchronously even without a socket.
This simulated presentation interface carries an AIVDM sentence. A and B
identify the two receiving ASM channels by model convention. A bound
socket additionally receives the AIS payload. Setting `aisRelayModule`
to a reporting module such as `^.reporting` enables automatic repetition
of eligible receptions that fit the broadcast block. The default empty
path keeps the relay disabled. Local sources and reports marked against
further repetition are skipped. The outer header carries the relay identity
and incremented repeat count. The original source stays inside. For
Message 26 the last 20 bits, including the selector, are cleared before
transmission.

[Fixture 230](../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test)
runs 0–15. Its [helper](../../tests/protocol/vdes/AsmAccessTestSupport.h)
builds external blocks and checks both radio arrivals, exact AIVDM
sentences including checksums, and socket delivery at the reception time.
Run 5 uses a fixture submission, run 8 leaves the relay disabled, and run
12 sends two real AIS frames with the relay enabled. Its input Message 26
carries a nonzero state. The one-slot turnaround bound depends on the
fixture's access draw. It is not a general deadline imposed by the clause.

## B20 · Distinguish two constraints from two records

RFC 9171 `5.3, 5.6 and 5.7 allow dispatch and reassembly work on the
same fragment. Under §5.10 deletion removes every retention constraint.
Section 5.11 permits discard after the last constraint is removed.

[Fixture 355](../../tests/unit/BundleStore_1.test) places dispatch and
reassembly constraints on one admitted fragment through the store API.
Removing either first leaves ordinary release blocked. Removing the
other permits release of the original bytes. A third trial instead
expires the fragment at 3,001 ms with both constraints still present.
The test checks both flags, the identity and the wire. A second sequence
remains protected until 3,002 ms. These are DTN clock values.

**The live agent evidence is partial.** Store clients can now hold these
constraints explicitly. The existing agent uses its own forwarding and
reassembly records. It handles local fragments through reassembly and
nonlocal fragments through forwarding. Its selected endpoint profile
does not exercise a multicast destination with both duties. No artificial
forwarding to the local node was added. The live agent tests cover
scheduled work, expiry, reassembly and reports individually. To close
this gap, observe deletion while two independent duties are actually
pending for one live agent identity.

## V64 · Resolve arrival times as well as codes

ITU-R M.2092-2 §A6-5 describes detection of up to four overlapping
satellite signals depending on modulation and coding. The detector
retains its strongest-match API and optionally returns local correlation
maxima for each code after combining carrier trials. The ship radio
emits `bulletinSS0Offset` and `bulletinSS1Offset` in chips relative
to the attempted reception. The detector receives a composite chip
stream without source labels.

[Fixture 404](../../tests/protocol/vdes/M20922VdeSatTraining.test)
compares those peaks with the known transmitters and timing. At 4,200
symbols/s and eight chips per symbol, 1 ms corresponds to 33.6 chips.

| Link 32 case | SS0 offsets | SS1 offsets |
|---|---|---|
| 3, aligned | 0 | 0 |
| 4, successive starts 1 ms apart | 0, 67 | 34, 101 |

Each isolated sender also produces its own expected code at offset zero.
Equal code and delay are indistinguishable in this model. The measured
peaks establish detection under the selected delay and carrier conditions.
They do not identify a satellite without the fixture's timing information
or require decoding all four payloads. The separate detector unit test
covers frequency trials and missing sources.

## A09 · Check complex samples at transmission

The AIS transmitter can now attach normalized complex data samples to
an actual transmission. Set `samplesPerBit` on `AisTransmitter`
to enable it. Zero is the default and preserves scalar-only operation.
The transmitter filters NRZI levels with a finite Gaussian kernel and
integrates frequency at modulation index 0.5. The selected transmit
bandwidth-time product is 0.4. The ramp remains part of the duration.

[Fixture 134](../../tests/protocol/ais/M13716AisGmskReception.test)
runs 0 and 1 each compare both the 226- and 480-level frames. Run 0
uses 16 samples per bit and run 1 uses 20. The observer uses the literal levels and an analytic
Gaussian integral. It checks unit magnitude and allows 0.00015 radians of
phase error per step and 0.002 radians accumulated. These numerical bounds
allow for sampling and finite filter support. Runs 2–9 verify the default
absence of a sample model. [Fixture 161](../../tests/protocol/ais/M13716AisVhfFraming.test)
checks training alternatives, flags, stuffing and frame integrity.

This covers the selected transmitter behavior of ITU-R M.1371-6 `A2-2.3
and A2-3.2.2. The receiver still uses packet-level decisions. Ramp shape,
RF transients and hardware demodulation are outside this comparison.

## V55 · Measure the mask and the service separately

ITU-R M.2092-2 `A1-2.1 and A6-4 define the satellite power flux density
mask and the sharing rules. Table 10 specifies 72 kchip/s and 0.25
roll-off for Link 28. For white chips and flat path gain, the squared
root-raised-cosine response has a flat center to 27 kHz and reaches zero
at 45 kHz on each side.

[Fixture 331](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
uses scalar power received at a vertical dipole. It integrates the modeled
spectrum in 97 overlapping 4 kHz bands from −50 to +50 kHz with 1 kHz
steps. Independent 10 Hz midpoint quadrature checks each band. Summing
25 disjoint bands recovers total power. The strongest band contains
4/72 of that power. This is a modeled spectrum derived from a measured
scalar reception. The medium still makes scalar interference decisions.

For this test a **complete interruption** means that every one of the
89 scheduled terrestrial frames during a satellite burst is lost while
both matched controls deliver all 89. The first and last starts are
176/75 seconds apart. This is a conservative test of service obstruction
consistent with the [ITU explanation of Radio Regulations 1.169](https://www.itu.int/en/mediacentre/backgrounders/Pages/radio-interference.aspx).
It provides no general packet-loss threshold or regulatory determination.

| Elevation | Peak relative to mask | Co-channel at 8 µW | Co-channel at 16 µW |
|---|---:|---:|---:|
| 54.2° | +0.068 dB | 0/89 | 89/89 |
| 54.4° | −0.080 dB | 0/89 | 89/89 |

Both separated-band and satellite-off controls deliver 89/89 at both
powers. The outage persists on the lower side of the mask. Fixture 332
checks selected resource priorities. The interference monitor operates
without a shore station or terrestrial MAC. V55 remains partial until the
protection comparison covers the operating service, its assignments and
representative receiver conditions. The observed loss remains visible
as a regression expectation.

## Review and reproduction

Implementation tracing and test review were separate. Three independent
reviewers read the selected tests, their helpers and the local standards
without inspecting implementation sources. They reviewed 19 native
fixtures and the Python waveform checks. Follow-up review verified the
additional absolute slot, physical channel, coincident transmission,
automatic presentation and no-reply comparisons. The [fixture index](tests.csv)
gives the exact paths, digests and run selectors.

| Scope | Native fixture IDs | What can still pass |
|---|---|---|
| A09, A47 | 106, 117, 134, 144, 161, 382 | An error specific to an occupied slot or a receiver demodulator outside this profile |
| B20 | 168, 169, 171, 180, 355 | A live agent retaining a second duty after the independently tested store has cleared its own flags |
| V22, V24 | 230, 263, 272, 398 | A routing error beyond the Table 88 codec or a delay shared by both outputs of the automatic relay |
| V55, V64 | 331, 332, 403, 404 | An unmonitored terrestrial outage or loss of one indistinguishable, coincident training signal |

The new comparisons have unconditional failure paths in both build
modes. All five formerly failing probes now pass in debug and release.
The following commands select the checks independently of the full
suite. The regular selectors include the same cases. The earlier
`--observed` option for these resolved cases now checks the corrected
outcome. Use the earlier revision to reproduce the original failures.

```bash
for mode in debug release; do
    for check in A47-sweep V22-message14 V22-message25 V22-message26 V24-table88; do
        MODE=$mode audit/conformance-current/check-boundary "$check" || exit 1
    done
done
```

The eight Python checks passed independently of native build mode.
The two-node TLS, independent wire peer and contact-refusal checks
passed 8, 8 and 3 cases respectively in each mode. The independent
peer needed its Python `cryptography` dependency. A debug socket
accept timed out during startup under load. A retry passed all eight
cases with unchanged timeouts.

The full replay used OMNeT++ 6.5.0 and INET 4.8.0 OSG. Every native
fixture ran separately through `tests/run-test`. The count includes
only runs on the final library for that mode, after any changes to the
fixture and its helpers. Each required a zero exit code, the named test
pass, an aggregate pass and no failures, errors or skips.

| Selection | Debug | Release |
|---|---:|---:|
| Native test files | 404/404 | 404/404 |
| Supplemental DTN cases | 19/19 | 19/19 |
| Separate checks of corrected behavior | 5/5 | 5/5 |

The five separate checks repeat cases already in the native fixtures.
They add no fixtures to the coverage total.
