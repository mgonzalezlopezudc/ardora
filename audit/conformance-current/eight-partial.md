# Reassessment of eight partial requirements

**V11 is covered for the selected two-channel startup traffic.** Seven
requirements remain partial. The [full ledger](requirements.csv) now
has 164 covered, seven partial, six outside scope and one unresolved.

The largest delay in the 32-seed sweep was 14 slots. An isolated AIS
ship missed 35 of 160 advertised transmission slots. In a separate ASM
experiment two radios received an encapsulated AIS Message 26, but
neither application socket delivered it. These comparisons run separately
from the default native selectors.

This [follow-up to the seven-step review](seven-steps.md) starts at
`d22dbb0f`. It uses test code, observable results and the cited standards.
It excludes ARDORA implementation source. The [fixture index](tests.csv)
gives the path, selector and digest for each numeric ID below.

## 1. A47 · Autonomous ITDMA timing

**Partial.** ITU-R M.1371-6 §A2-3.3.4.1.1 describes selecting the next
slot before sending the announcement. Section A2-3.3.7.3.2 and Table 20
make the offset channel-specific. For allocation code 5, add 8,192
to the transmitted increment. The [reporting test](../../tests/protocol/ais/M13716AisClassAReporting.test)
compares that prediction with the next Message 3 radio departure on
the same channel. It allows one simulation tick for rounding.

For example, seed 0 transmitted at slot 2,256 and advertised an offset
of 13,500. The intervening report at 9,009 used the other channel.
The ship returned to the original channel at 15,767, eleven slots
after the advertised 15,756. A listening station could reserve the
wrong slot. This experiment measured no effect on a second station.

| Isolated seeds 0–31 | Result |
|---|---:|
| Testable announcements, five per seed | 160 |
| On time | 125 |
| Late | 35 |
| Early | 0 |
| Seeds with at least one miss | 22 |
| Delay among misses | 2–14 slots, about 53–373 ms |

The vessel stays anchored at a constant reporting interval. There is
no shore assignment, poll, change of reporting rate or other user.
The sweep checks that no other emission occupies the advertised slot
on either channel. The last-transmission rule for increment zero does
not apply to these extended allocations. I found no applicable exception
in the access and scheduling rules for this isolated case. This is a
repeatable discrepancy against a recommendation.

An exploratory trace gives a useful way to narrow a future investigation.
Take the intervening opposite-channel departure and add 6,750 slots
(one nominal three-minute interval). All 35 misses were announced
2–8 slots earlier than that reference. Nine successful announcements
were also two slots earlier. The relationship alone cannot explain
which transmissions move.

## 2. B20 · Bundle retention after deletion

**Partial.** RFC 9171 §§5.3–5.5 and 5.7–5.11 distinguish forwarding,
reassembly and storage. Deletion must remove every retention constraint.
A node may still retain unconstrained bytes. An observed forwarding
record, expiry time and scheduled copy can all reflect the same obligation.

The earlier relay experiment did not explicitly enable fragment forwarding
and reassembly capacity. [TrafficPared](../../tests/protocol/dtn/BundleTrafficPared.test)
now enables forwarding at the relay and gives each receiving agent five
bytes of reassembly capacity. The two nodes have distinct administrative
identifiers. The service moves between them while the next hop and contact
stay fixed. Each case checks the two fragment arrivals and samples the
suffix's forwarding state at 299 ms and 2.1 s.

| Run | Destination service | Second fragment arrives | Observed outcome |
|---:|---|---:|---|
| 15 | Downstream | 401 ms | Forwarding record and expiry at 299 ms, two byte-exact submissions, downstream delivery of `ABCDE` |
| 16 | Relay | 401 ms | No forwarding record or submission, local delivery of `ABCDE` |
| 17 | Relay | 2,003 ms | No forwarding record, submission or stale delivery |

The first run demonstrates a usable route. The next two exercise local
membership. None establishes two concurrent constraints on the same
fragment. The §5.3 rule against forwarding to oneself also limits what
can be inferred from local delivery.

[Reassembly](../../tests/protocol/dtn/BundleReassembly.test) runs 25–29
complete the first application data unit at 1.030 s. A different unit
arrives in three pieces at 1.910–1.930 s, before the first lifetime
reaches equality at 2 s. The last run moves those pieces to 2.010–2.030 s.

| Entry limit | Byte limit | Second unit | Deliveries | Refusals |
|---:|---:|---|---:|---:|
| 1 | 8 or 10 | Before expiry | 1 | 3 |
| 2 | 8 or 10 | Before expiry | 2 | 0 |
| 1 | 10 | After expiry | 2 | 0 |

The entry limit discriminates between the outcomes. Refusals alone
cannot identify a retained constraint. Both a capacity policy and a
stale reassembly flag could produce those observations. A decisive
test needs separate evidence of two active constraints on one subject,
removal of one while the other survives and removal of both on deletion.
The optional deletion-report decision in run 13 remains separate.

## 3. V11 · Learning during the first minute

**Covered for the selected startup traffic.** ITU-R M.2092-2
§A3-4.5.7.6 recommends monitoring for one minute and building a member
directory and frame map before transmitting. Three observations support
the decision.

* [NetworkEntry](../../tests/protocol/vdes/M20922AsmNetworkEntry.test)
  run 14 sends one new source per channel in every slot. Before each
  pair, neither source is known. One tick before 60 s the station must
  know all 4,500 identities, each on exactly its transmitted channel.
  The two radios generate synthetic traffic to test every slot.
  The source count has no population significance.
* Runs 0–13 check silence, expiry, live reservations, repeated sessions
  and first transmissions. Changing the addressed peer, damaging the
  observation or letting it age out tests whether channel preference
  depends on that peer. The
  [candidate test](../../tests/protocol/vdes/M20922VdesAisAsmCandidateRules.test)
  checks a shore reservation and its neighbors independently.
* [Ratdma](../../tests/protocol/vdes/M20922AsmRatdma.test) runs 23–34
  receive two position reports from one shore identity followed by a
  one-slot booking. Two other stations book slot 2251 on opposite AIS
  channels. Terrestrial traffic competes for 2250. The transmitter uses
  the same candidate window and controlled draws in all twelve cases.

The receiving site is at 52° N. Reports at 53.98° and 54.02° N straddle
the 120 nautical mile boundary in §A3-4.3.6(2.2) for co-located AIS.
The actual fixed radio positions do not change. Both report orders
and both unchanged histories are tested with seeds 1, 2 and 3.

| Latest reported position | Shore booking at 2252 | Last candidate tier needed | Observed ASM start |
|---|---|---:|---:|
| Near | Unavailable | 5 | 2251 |
| Distant | Reusable | 4 | 2252 |

Five free choices plus two lower priority choices leave one opening
in the eight-candidate set. With a distant shore station, 2252 fills
it. Otherwise 2251 enters the set. The test declines 2250 and accepts
the next eligible choice. It checks the medium event and delivery.
These exact slots follow from the fixture controls. The standard
permits other random draws.

Exploratory runs with spare candidates or seed 0 did not discriminate
between positions. One seed 4 trial produced no observed ASM start.
Those trials establish no general seed-independent result. The selected
profile uses the equipment coordinator with a separate controlled
transmitter. The tests establish learned identities, selected slot
assignments and use of reported shore positions. They cannot establish
every member's stored coordinates or every possible frame map.

## 4. V22 · AIS messages carried by ASM

**Partial.** M.2092-2 §A3-7.3 and Table 26 distinguish configured
repetition, clearing communication state and immediate output of
received messages as VDM sentences at the presentation interface.

The [broadcast fixture](../../tests/protocol/vdes/M20922AsmBroadcastDelivery.test)
separates three paths. Run 5 receives Message 8 on each AIS channel.
A test callback submits the data to ASM. The original and outgoing
identities coincide. Run 8 leaves that callback passive with a distinct
original sender. It observes both AIS receptions and no ASM broadcast
matching the probe. No automatic repeater is configured by that run.

Run 6 injects a separately packed Message 0 from repeater 244001003,
carrying Message 8 from 244001099. Both sockets must recover the inner
identity, repeat count, application identifiers and payload at the
expected arrival time. This directly tests reception with distinct
identities. It cannot show how an automatic sender constructs the block.

Diagnostic run 7 carries an 88-bit unaddressed Message 26. The sum is
40 header bits, 24 binary data bits, four spare bits and 20 bits for
the selector and communication state (M.1371-6 Table 81). The first
draft omitted the four spares. Only the corrected vector counts.
Both radio ports delivered the original block without bit errors.
Neither socket reported the inner message. The strict comparison
requires both callbacks. The observation control requires both to be
absent. Socket output alone cannot establish VDM presentation or a
presentation-interface violation. An outgoing test still needs a
state-bearing input with nonzero state and independently observed
zeroed bits.

## 5. V24 · VDE wire layouts

**Partial.** M.2092-2 §A4-4.5 and A5-3.3 specify most-significant-byte
first order for multibyte fields. The new checks compare independent
wire bytes and decoded values in both directions.

* [Terrestrial control](../../tests/protocol/vdes/M20922VdeTerFrameBoundaries.test)
  crosses the Table 36 interval values 0, 255, 256 and 511 with all
  four specified status values. Quotas include 0 and 127. The 255/256
  pair catches loss of the ninth bit. The Link 11 rejection test checks
  local policy. The bulletin-slot rule in §A4-4.8.1 says which link to
  use in those slots. Its converse does not follow.
* [Satellite modes](../../tests/protocol/vdes/M20922VdeSatModes.test)
  retains the all-zero Table 76 quality fields and adds quality bytes
  `00 31 82 ff` in four different records. Table 80 acknowledgment
  checks read the quality field alongside one-hot loss masks and
  interleaved histories. Numbered-fragment payloads now change across
  256-byte boundaries so swapping whole regions no longer passes.

These checks concern field placement. They do not measure quality
estimation from the received signal under §A2-1.2.8. The selected
vectors leave other layouts open, including separate short-data
acknowledgments in Tables 81 and 83 and the destination-free
uplink in Table 88.

## 6. V55 · Terrestrial reception during satellite transmission

**Partial.** M.2092-2 §A6-4 recommends avoiding harmful interference.
The [54 cases](../../tests/protocol/vdes/M20922VdesSharedInterference.test)
compare co-channel reception with a separated band and a terrestrial-only
control at each of 18 operating points. The new cases hold the terrestrial
range at 1 km and the satellite slant range at 1,200 km. Each sends 89
terrestrial frames.

| Elevation | Estimated flux minus §A1-2.1 limit | Co-channel at 1.6 µW | Co-channel at 12.5 W | Both controls at either power |
|---:|---:|---:|---:|---:|
| 54.2° | +0.068 dB | 0/89 | 89/89 | 89/89 |
| 54.4° | −0.080 dB | 0/89 | 89/89 | 89/89 |

The mask crossing did not restore weak-signal reception. Increasing the
terrestrial power did. The comparison uses the actual scalar reception
at a vertical dipole, checked against free-space loss and dipole gain.
It converts received power to flux using isotropic effective aperture
and assumes a white-chip spectrum with a flat central 4 kHz of the
72 kchip/s Link 28 waveform. Above-limit stimuli are deliberate controls.
The radio does not measure a spectrum.

The paired losses show interference in this model. They do not determine
whether service degradation is harmful under representative conditions.
That judgment needs an operational reception criterion and measured or
independently validated spectral power at the protected site. Resource
avoidance in [SharedMode28](../../tests/protocol/vdes/M20922VdesSharedMode28.test)
addresses a separate part of the recommendation.

## 7. A09 and V64 · Waveform evidence

### A09 · Gaussian minimum shift keying

**Partial.** The [framing](../../tests/protocol/ais/M13716AisVhfFraming.test)
and [radio](../../tests/protocol/ais/M13716AisGmskReception.test)
fixtures compare encoded levels, flags, stuffing, checksums, duration
at 9,600 bit/s and reception decisions. A scalar transmitter with the
wrong pulse shape could preserve all of those observations.

The new [reference test](../../tests/protocol/ais/test_compare_gmsk_observations.py)
uses M.1371-6 §A2-2.3 independently of the radio. Reversing one symbol
changes the integrated phase by twice π times the modulation index.
The test obtains an index of 0.5. Dividing out the rectangular symbol
response gives a filter amplitude of 1/√2 within 0.0001 at 0.4 cycles
per bit. It checks both 16 and 20 samples per bit. This validates two
properties of the reference generator. Establishing actual modulation
still requires transmitted complex samples aligned with the input bits.

### V64 · Overlapping satellite signals

**Partial.** M.2092-2 §A5-2.5.2 discusses two overlapping waveforms.
Section A6-5 describes detection of up to four signals depending on
the satellite modulation and coding scheme. It does not require four
payload decodes under every geometry.

The [detector](../../tests/unit/VdeSatBulletinDetector_1.test) resolves
four synthetic preambles with distinguishable code or carrier combinations.
The fixture searches 25 frequency bins. With one code and carrier, the
new comparison injects four start delays at 5, 21, 37 and 53 chips. It
makes each signal dominant in turn. The reported peak follows that delay
for both codes. A single peak cannot count four senders.

The [ship radio](../../tests/protocol/vdes/M20922VdeSatTraining.test)
checks each isolated payload, actual source identities and the two-bit
code mask during overlap. Several sources can contribute to one bit.
A receiver that detects only one source per code could pass. The missing
comparison is an integrated observation of four distinguishable
acquisitions, for example four carrier and delay pairs with each
transmitter removed in turn.

## Independent assessment

Three fresh GPT 6.2 Sol reviewers at medium effort reviewed the 22
native fixture paths below and relevant test helpers. Three GPT 6.1
Terra reviewers at high effort assessed the same questions independently
before seeing findings to challenge. The cross-review covered the
corrected identities and spare bits, the new capacity controls and the
revised wire vectors. Both AIS/ASM reviewers then examined the final
full-minute sweep. No reviewer inspected ARDORA implementation source.

One reviewer retained a broader V11 concern about complete coordinates
and frame maps. The scoped decision credits the actual use of the
tested positions and reservations, supported by exhaustive slot and
channel coverage for the broadcast identities. It leaves the broader
claim open. The other seven decisions retain a specific missing
observation or counterexample above.

The following verdicts apply in **debug and release**. Exception checks,
the test check macros and output comparisons remain active in both.
“Effective” describes what the comparison can distinguish, even when
the observed result fails it. Each row concerns the stated claim only.

| Fixture ID | Requirement | Test or helper lines | Assessment |
|---|---|---|---|
| 106 | A47 | 430–451, 523–581 | Effective for the selected binary carrier and announced RF start. |
| 117 | A47 | 39–111, 158–164 | Effective for ordinary runs 0–1. Runs 2–36 need the external comparison to enforce timing. |
| 144 | A47 | 463–480 | Effective for packed increments, indirect for scheduling. |
| 382 | A47 | 90–124, 150–199 | Effective for access after scripted edge allocations. |
| 134 | A09 | 75–143 | Effective for packet levels, timing and decisions. Indirect for modulation. |
| 161 | A09 | 39–61, 94–114 | Effective for framing and encoded levels. A different pulse shape could pass. |
| 168 | B20 | 65–89, 139–155 | Effective for identity-specific forwarding cleanup and local reports. |
| 169 | B20 | 98–122, 167–198, 302–321 | Effective for capacity and expiry outcomes. Indirect for removal of a retention flag. |
| 171 | B20 | Scheduled helper 178–208, 292–298 | Effective for record, schedule and expiry. All three can disappear while another obligation remains. |
| 180 | B20 | 153–185, 241–288, 314–334 | Effective for separate forwarding and local delivery paths. Partial for simultaneous obligations. |
| 355 | B20 | 22–97, 137–155 | Effective for store accounting and retained bytes. Indirect for protocol constraints. |
| 241 | V11 | 28–66 and ASM helper 543–570, 669–675, 919–971 | Effective for identity and channel throughout startup, selected reservations, silence and first access. |
| 246 | V11 | 38–135 and ASM helper 829–841 | Effective for the position-dependent RF choice with fixed draws. |
| 323 | V11 | Equipment helper 205–249, 634–645 | Effective for the learned tier. Indirect for RF access. |
| 230 | V22 | ASM helper 166–203, 610–635, 732–761, 788–826 | Effective for incoming Message 8 identity and socket timing. Partial for configured repetition. Diagnostic 7 needs the external delivery check. |
| 263 | V24 | 43–68, 167–255, 322–375 | Effective for sampled satellite vectors including asymmetric quality fields. |
| 272 | V24 | 11–80 | Effective for the selected six-block bulletin. Unchecked decoded fields could differ. |
| 398 | V24 | 54–156, 175–230 | Effective for sampled control and fragment layouts. Link 11 rejection is local policy. |
| 331 | V55 | Satellite helper 320–375, 1180–1209, 1958–1977 | Effective for scalar power and reception. Indirect for spectral compliance. |
| 332 | V55 | Satellite helper 1335–1407, 2137–2169 | Effective for selected resource conflicts. Terrestrial reception could still degrade. |
| 403 | V64 | 12–174 | Effective for synthetic peaks and dominant delay. Indirect for integrated acquisition. |
| 404 | V64 | Satellite helper 1708–1792, 1951–1956, 1987–1996 | Effective for isolated payloads and code masks. Partial for counting overlapping sources. |

Helper references point to
[scheduled bundles](../../tests/protocol/dtn/BundleScheduledTestSupport.h),
[ASM access](../../tests/protocol/vdes/AsmAccessTestSupport.h),
[equipment](../../tests/protocol/vdes/EquipmentTestSupport.h)
and [satellite bulletins](../../tests/protocol/vdes/VdeSatBulletinTestSupport.h).

## Release checks with deliberately altered inputs

Seven temporary copies failed at the intended comparisons. Each changed
one stimulus or expectation. The unmodified cases passed. These controls
test whether the fixtures can detect particular errors.

| Change in a temporary copy | Failure observed |
|---|---|
| Omit the last channel B broadcast | Missing directory entry at slot 2249 on channel 1 |
| Predict the transmit slot from the older shore position | Actual 2251, expected 2252 |
| Replace the original Message 8 identity with the repeater identity | Wrong inner sender |
| Reverse the four allocation quality values | Table 76 wire bytes differ |
| Discard bit 8 of the selection interval | Table 36 wire bytes differ |
| Allow one reassembly entry where two were expected | Wrong delivery count |
| Keep the first detector signal strongest on every trial | Wrong SS0 peak at delay 21 |

## Replay

The review used OMNeT++ 6.5.0 and INET 4.8.0 OSG at `d32fbda9`.
Each native result requires a zero exit status, the named test pass,
an aggregate pass and no skipped cases. Helper-dependent tests were
replayed after changes. The seven Python reference tests ran separately
from the native build modes.

| Selection | Debug | Release |
|---|---:|---:|
| Native fixture paths | 404/404 | 404/404 |
| Supplemental DTN cases | 19/19 | 19/19 |
| A47 sweep, exact timing | 125/160 | 125/160 |
| A47 individual seeds 0, 1, 3 | 3 failed | 3 failed |
| V22 Message 26 socket delivery | 1 failed | 1 failed |
| V18 extra finite-transaction checks | 2 failed | 2 failed |
| Reproduction of the seven diagnostic outcomes | 7/7 | 7/7 |

The individual seeds overlap the sweep. V18 asks for a reservation
between two independent finite transactions. The [prior decision](remaining15.md)
explains why this extra expectation does not change the scoped verdict.
A successful reproduction means the recorded discrepancy was observed.

Run these commands from the repository root with the matching libraries.
Each strict command below currently returns nonzero. Add `--observed`
to reproduce the recorded result. Use `MODE=debug` for the other build.

```sh
MODE=release audit/conformance-current/check-boundary A47-sweep
MODE=release audit/conformance-current/check-boundary V22-message26
```
