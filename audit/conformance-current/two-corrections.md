# Live retention and terrestrial sharing

**170 of 178 requirements are covered within scope.** B20 is covered.
V55 remains partial. Six requirements remain outside the selected
profile and U01 still needs licensed source text.

This review starts from `fb5ae281`. It follows up the two partial
requirements in the [previous assessment](seven-corrections.md).

## B20 · What happens to a fragment during deletion?

RFC 9171 §3.1 defines a retention constraint by its effect on discard.
Section 5.10 Step 2 requires unconditional removal of every constraint.
Section 5.11 permits subsequent discard. The recommendation to issue a
requested, enabled deletion report is a separate check in Step 1.

[BundleTcpResidenceExpiry](../../tests/protocol/dtn/BundleTcpResidenceExpiry.test)
uses two separate observations. In run 0 the sender holds the bundle
during forwarding and while TCPCL has unsent segments. After sending
END only Forward pending remains. After the final acknowledgment both
holds are gone. The unsent-segments hold is an ARDORA policy.

Run 7 admits two fragments with the same source, creation time, offset
and length but different sequence numbers. Sequence 0 has a 44 ms
lifetime. Under §5.5 its age first exceeds that lifetime at 1.045 s.
One nanosecond before expiry both holds exist. One nanosecond after,
neither hold, the deadline nor the forwarding record remains. Only START
went out. The session terminates at the deadline and sequence 1 remains
available for forwarding.

The [store test](../../tests/unit/BundleStore_1.test) separately inhibits
ordinary discard with Dispatch pending and Reassembly pending, checks
both removal orders and expires a fragment with both set. The live test
uses one RFC-named constraint and one local constraint. It does not
establish simultaneous forwarding and reassembly at a multicast node.
[Scheduled retention](../../tests/protocol/dtn/BundleScheduledRetention.test)
run 3 checks the serialized deletion report and the return path.
[Traffic paring](../../tests/protocol/dtn/BundleTrafficPared.test) run 13
still records an exception to the reporting recommendation for a bundle
already expired at ingress.

## V55 · Can both ships receive during a shared downlink?

**Partial.** ITU-R M.2092-2 §A6-4 gives priority to applicable shore
assignments. Outside shore coverage ships use the default terrestrial
bulletin board (TBB). The section also references the power flux density
mask in §A1-2.1. A flux estimate alone cannot establish service delivery.

The [scripted comparison](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
keeps the original 89-frame loss case. The [operating comparison](../../tests/protocol/vdes/M20922VdesSharedMode28.test)
adds two ships using the upper random access channel. Runs 15–20
check a duplex shore board. Runs 21–26 use the default map. A third
ship receives satellite data. The test checks the actual terrestrial
bytes, carrier, bandwidth, power, arrival interval and application
delivery. The activated satellite link must also deliver its 500 bytes.

| Shore / default runs | What changes | Observed outcome |
|---|---|---|
| 15 / 21 | No satellite data | Terrestrial delivery |
| 16 / 22 | 12.5 W Link 28 overlapping an 8 µW terrestrial signal | Satellite delivery only |
| 17 / 23 | Reduce satellite power to 6.25 W | Both delivered |
| 18 / 24 | Restore 12.5 W satellite power and raise terrestrial power to 16 µW | Both delivered |
| 19 / 25 | Use 12.5 W for each sender | Both delivered |
| 20 / 26 | Restore 8 µW and allow the terrestrial sender to sense the downlink | Both delivered after terrestrial deferral |

The experiment holds the receiver at −109 dBm. The sender uses −85 dBm
to hide the satellite in the overlap trials and −109 dBm in the last
pair. With reuse of free data slots disabled, the upper random access
slots are 4758 and 5094, respectively. Their positions within TDMA
channel 0 are 13 and 9 (§A4-4.14, Figure 28). The moment of the access
draw, the seed and the tested powers are local controls.

**Why strong packets were lost.** An exploratory run allowing free data
slots showed the terrestrial receiver attempting a Link 28 frame at
125.602 s. At 126.133 s it skipped a 12.5 W terrestrial transmission
even though the wanted received power was about 407 nW against 0.096 pW.
The terrestrial data radio now treats Link 28 as interference without
locking its demodulator to the satellite preamble. The same exploratory
run then delivered the message. The weak overlap failure remains
observable. The service comparison uses a different, fixed random
access slot to remove dependence on free data slot reuse.

At 54.4° elevation and 1,200 km slant range, the estimated central
4 kHz flux is below the mask for both satellite powers. The estimate
uses scalar reception, a vertical dipole and an idealized chip spectrum.
The 6.25 W result is a sensitivity check. It cannot prescribe a safe
transmit setting for other paths. The two remaining observed losses,
limited resource samples and absence of a calibrated service impairment
criterion preclude a general protection claim. The earlier uplink and
duplex cases still check only selected grants and reception decisions.

### Satellite-exclusive downlink

Runs 27 and 28 repeat the loss cases 16 and 22 with satellite-exclusive
pair A (ITU-R M.2092-2 §A6-4 and Table 64). The 8 µW terrestrial message
now arrives in both cases. The satellite delivers the same 500 bytes at
12.5 W. On each pair, the downlink begins at 125.598 s and covers the entire
terrestrial message at its receiver. The terrestrial sender uses slot 4758 in all four
cases. This controls for reduced power and delayed access. Switching
pairs changes both the band and the physical mode.

| Downlink | Carrier | Bandwidth | Link ID | Logical channel | Terrestrial result |
|---|---:|---:|---:|---:|---|
| Shared pair C | 161.8375 MHz | 100 kHz | 28 | 27 | Lost |
| Exclusive pair A | 161.9125 MHz | 50 kHz | 25 | 3 | Delivered |

The test matches the assignment and first data burst to absolute slots
4590 and 4710, including the configured 2 ms advance (Figures 52–53).
Each controlled run also checks all 16 lower-band Link 11 fragments
from shore 244000001. The four-fragment sequence starts at minute slots
12, 90, 96 and 102 and repeats every minute in this fixture. These exact
times describe the selected schedule. Other schedules and upper-leg
bulletins remain untested here.

In temporary release copies of run 27, forcing pair C or changing the
satellite power to 6.25 W independently triggered the expected checks
at 125.598 s. The unchanged run completed. The comparison establishes
an alternative configuration for these paths. It leaves the original
co-channel outage and the V55 partial verdict intact.

## Scope decisions

| IDs | Decision and evidence needed to revisit it |
|---|---|
| J03, J04 | Keep baseline JANUS coding outside the packet profile. ANEP-87 A v2 `2.1.3–4 require the encoded bits and their permutation. A separate baseline encoder and independent 144-bit vectors would make these the first candidates for a coded PHY profile. J09 covers an optional chat path. |
| J07, J08b | Frequency hopping and transmitted symbol values require an observable sequence of tone pairs and preamble and payload symbols. The timing check in J08a cannot recover them. Add these together after baseline coding. |
| J16 | The schedule formulas in Annex E apply to version 3. The selected JANUS version is 4. Revisit only if legacy interoperability enters the profile. |
| V01 | M.2092-2 `A2-1.2.4, A2-1.2.6 and A3-3.5 require observable coding and scrambling for the selected ASM links. Logical packet CRC and airtime leave this outside the current profile. Add independent coded vectors if that profile expands. |

**U01 remains unresolved.** A search of the local standards collections
and connected Drive found no licensed NMEA 0183 v4.30 text.
[NMEA's specification page](https://www.nmea.org/nmea-0183.html) describes
access by purchase. The local VDM and VDO vectors establish regression
behavior. Resolving this row requires the licensed sentence definitions
for splitting, fragment references, fill bits and checksums.

## Review and reproduction

At the preceding review, two independent reviewers read exported test sources, fixture helpers
and the selected standards without consulting the implementation.
The B20 review covered the store and live deletion cases. The V55
review covered the two shared downlink fixtures and the outside-coverage
uplink control. Both reviewers checked the strengthened comparisons
in the exported test sources. A final run 7 assertion additionally checks that START
precedes expiry and that the termination and reply have the expected
flags and reason. All new comparisons throw in both build modes.

The terrestrial review confirmed the sampled random access positions.
In the controlled runs the test requires a transmitted lower-leg TBB
and excludes satellite transmissions from its 25 kHz band throughout.
In the shared-band cases the allocation must precede the data and match
the vessel, logical channel 27, Link 28 and session. Upper-leg TBB use, general
bulletin timing and complete satellite bulletin contents remain outside
these checks.

For targeted replay, build ARDORA in each mode and run the following
from the repository root with its OMNeT++ and INET environment active.

```sh
for mode in debug release
do
    MODE=$mode tests/run-test tests/protocol/dtn/BundleTcpResidenceExpiry.test \
        tests/protocol/vdes/M20922VdesSharedMode28.test \
        tests/protocol/vdes/M20922VdesSharedInterference.test
done
```

## Targeted replay after the pair A addition

All 34 fixtures that include `VdeSatBulletinTestSupport.h` passed in
debug and release with zero skips. This includes all 29 runs of
`M20922VdesSharedMode28` in each mode. The full suite results below
precede the two additional runs. The follow-up changed test code and
documentation only.

## Full replay at `168db358`

| Checks | Debug | Release |
|---|---:|---:|
| Native fixtures | 404/404 | 404/404 |
| TCPCL TLS cases | 8/8 | 8/8 |
| Independent TLS peer cases | 8/8 | 8/8 |
| Contact refusal cases | 3/3 | 3/3 |

Each native result required a zero exit status, the named fixture pass,
aggregate pass, and zero failures, errors or skips. The replay used
OMNeT++ 6.5.0 and INET 4.8.0. The native counts are fixture files.
The eight TCP residence runs, 27 Mode 28 runs and 66 scripted
interference runs are included in those counts. The [fixture index](tests.csv)
gives the selected runs and file digests. The 19 supplemental cases in
each mode are separate. A passing fixture can reproduce a known loss,
as runs 16 and 22 do here.
