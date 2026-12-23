# Follow-up on the 15 partial requirements

**Six comparisons now have direct evidence within scope.** B05, B15,
B23, V18, V42 and V62 bring the [requirements ledger](requirements.csv)
to 162 covered out of 178. Nine are partial. Six remain outside the
selected profile and U01 still requires licensed text. These counts
measure test coverage. They do not certify every operating mode.

| Remaining work | Requirements |
|---|---|
| P2 | B20, V11, V55 |
| P3 | A09, A47, V22, V24, V47 |
| Additional profile | V64 |

This review starts at `a7a15887`. Fixture numbers refer to the
[test index](tests.csv). The [comparison ledger](expansion.csv)
records the selected runs, observable behavior and limits.

## 1. V18 and queued messages

ITU-R M.2092-2 Annex 3 §6.4 recommends MITDMA for multiple queued
messages and repetitive transmissions less than 4500 slots apart.
Section 6.4.1 starts a chain with single-slot random access. Table 20
uses counter 1 for the last finite block. Section 7.4 and Table 27
associate a session with a presentation interface transaction.

**The two stricter comparisons still fail in each mode.** They demand
an advance reservation from the last block of one finite transaction
to the start of another. Neither the queue recommendation nor the
transaction rules prescribe this particular handoff. Fixture 236
runs 2 and 3 check two independent chains with an intervening quiet
period. Fixture 240 runs 3 and 4 check the recommendation directly.
Two recurring requests are queued before access, and the first burst
announces the slot used by the second 300 slots later, with and without
coding. Separate cases exercise 4499 and 4500. This coverage decision
changes no scheduler behavior or expected output.

## 2. Bundle deletion and status records

**B15.** RFC 9171 §5.6 step 3 requires deletion on a detected CRC
mismatch. Sections 5.1 and 5.10 distinguish deletion from reporting.
Fixture 166 compares the complete reason-8 report and the indication
returned to the sender after damage to a Hop Count, private extension
or payload block. It checks the ingress wire, retention before contact,
forwarding and delivery. Runs 25–28 distinguish a cleared request,
disabled reporting, enabled reporting and an intact subject. Runs 29
and 30 corrupt the payload and primary checksum respectively. Only the
first leaves a validated reporting destination.

The agent now reports a bad canonical CRC on eligible plain whole
bundles when deletion reporting is enabled and requested. It exposes
only the validated primary metadata on this failure path. The result
does not extend to every malformed syntax, protected input or fragment.

**B23.** Fixture 353 compares independently assembled CBOR with the
four ordered assertions in §6.1.1. All 15 nonempty masks run with
and without distinct timestamps. Fragment vectors check offset and
payload length. Delivery of a fragment and inconsistent timestamp
presence remain unsupported. Reasons 8 and 11 also appear in combined
whole-bundle records. Additional status items beyond the four defined
positions remain outside this comparison.

Fixture 166 runs 31–33 inject one 92-byte record. Its two CRC-32C
values are `4d6c0df9` and `79e18e93`. Reception at 1050 ms and deletion
at 1090 ms must produce two indications for one subject. The agent
counts the administrative bundle once for storage accounting. Its
policy rejects the complete record if either required indication is
disabled. That policy and indication order are local choices. RFC 9171
permits combined reports without requiring a sender to combine them.

**B20 remains partial.** Fixture 168 now queries the stored wire
deadline as well as the forwarding record. After expiry it also
checks that the subject has no scheduled snapshot. Removing only the
forwarding record cannot pass the earlier deletion check. These
observations still concern one forwarding obligation. Section 5.10
requires removal of every retention constraint on the same bundle.
Section 5.11 permits later physical reclamation.

## 3. V11 and the startup directory

Fixture 241 checks the one-minute monitoring interval and maps
scheduled sources to their reservations. The MAC now records
successfully decoded scheduled and addressed senders alongside
ordinary broadcasts. Runs 9–13 exercise both channels. A message on B
in slot 37 affects addressed access in slot 2286. A different target,
disabled preference, damaged frame or a request in slot 2287 selects
A. The first transmission must match the request time, source,
destination, application ID and payload.

The `preferObservedChannel` switch defaults to false. The one-minute
history and preference for the sole recently heard channel are model
choices. Annex 3 §4.5.7.6 also discusses reported positions and
possible shore stations. The new comparison does not establish those
parts of the directory or the behavior of later retries.

## 4. V55 and interference

Fixture 331 compares 89 terrestrial frames per condition. For this
deterministic experiment, any loss relative to both the silent and
frequency-separated controls is a service degradation. Annex 6 §4
specifies no universal packet-loss threshold.

| Terrestrial power at 1 km / 10 km | Co-channel | Separated | Satellite data silent |
|---|---:|---:|---:|
| 12.5 W / 12.5 W | 89 | 89 | 89 |
| 1.6 µW / 160 µW | 0 | 89 | 89 |
| 0.8 µW / 80 µW | 0 | 0 | 0 |

Counts are per distance. Only the middle pair demonstrates an
incremental loss. The weakest signal fails in both controls.

The measured Link 28 burst uses 12.5 W and 100 kHz. Table 10 gives
72 kchips/s and 0.25 roll-off. For white chips and root-raised-cosine
transmit shaping, a central 4 kHz band contains 4/72 of the power.
Divide this power by four pi times the squared slant range, convert
to decibels and add the directional gain. Linear interpolation in dB
between the 80° and 90° samples of Table 58 gives approximately
−139.64 and −139.50 dBW/m² per 4 kHz at the two monitor positions.
Both fall below the Annex 1 §2.1 mask near −131. A hypothetical 8 dBi
peak aimed at the same receiver yields about −126.16, above the mask.

These are antenna and spectrum sensitivity calculations. The scalar
radio still uses its original propagation model. A claim about harmful
interference in service needs directional reception and a protection
objective for the selected terrestrial service.

## 5. Transmission, relay, scheduling and admission

- **A47.** Fixture 382 now compares extended increments of 16382 and
  16383 for three slots under M.1371-6 Annex 2 Table 20. Both cases
  require the first following candidate and actual RF access. The
  extreme announcements still come from a scripted sender.
- **V22.** Fixture 230 submits one tick either side of two slot
  boundaries. It checks the exact next transmission, all inner AIS
  Message 8 bits and delivery at RF completion plus propagation.
  Annex 3 §7.3 automatic repetition would begin at reception of
  original AIS traffic. The fixture starts at a socket request.
- **V42.** Fixture 286 observes the new `racCandidateSearchStarted`
  signal, emitted before the MAC enumerates slots. A request enters
  one tick before activation. In cases 4, 6 and 7–76 the first
  search must begin at activation with the correct absolute slot.
  The fixture also compares the first draw, all 69 selected ranks,
  transmitted slots, late AIS reservations and recipients. The
  signal supplies timing evidence unavailable from a deferred random
  draw alone.
- **V47.** Fixture 259 sends twelve distinct probes around six guard
  transitions. At 600 km the later burst can finish before the next
  downlink but occupies the guard. On the active pair A schedule,
  only probes 6, 8 and 10 reach the satellite application. The
  3000 km scripted case checks arrival geometry. Fixture 254 checks
  custom schedule maps. Admission on those custom schedules remains open.
- **V62.** Fixture 264 cases 5–7 check ordinary and simplified 5 W
  terminals, then halve downlink power. They compare the full paging
  response, including the channel quality indicator (CQI), padding
  and checksum. The terminal class defaults to ordinary and is set
  separately from power. Paging responses and resource requests now
  signal the configured class and most recently received ASC quality.
  Only paging has an autonomous byte-level comparison here.

  Case 8 supplies controlled measurements after Link 32 decoding.
  Table 11 specifies 50 kHz and 4200 symbols/s. Annex 2 §1.2.8 maps
  symbol SINR in dB to a byte by rounding 40 plus four times the
  estimate and limiting it to 0–255. The earlier subframe supplies 140.
  At slots 3060 and 3075 the new subframe supplies 40 and 80. The
  response must contain 60. This tests the chosen mean of per-burst
  codes independently of the radio's SINR estimator.

## 6. Framing and simultaneous reception

- **A09.** Fixture 161 flips each NRZI level separately in an
  independent packet. The local decoder rejects every alteration.
  Strict training rejection is a profile choice. The scalar radio
  supplies no continuous GMSK phase trace.
- **B05.** Fixture 353 checks five-field canonical payloads of 0, 1,
  23 and 24 bytes under the explicit `decodeWithOptionalPayloadCrc`
  policy. It compares payload offsets and lengths and rejects missing
  mandatory fields and extra checksums. RFC 9171 §4.3.2 permits this
  omission. The primary CRC requirement and the stricter default BPA
  admission policy are unchanged.
- **V24.** Fixture 263 adds 32 Table 75 resource-request vectors,
  varying both nibbles and both satellite ID endpoints. The reserved
  transmit byte must be zero. Rejection of nonzero values is a local
  receiver choice. Other packet layouts still need independent vectors.
- **V64.** Fixture 403 recovers four co-timed signals reusing the
  same code on separate carriers in a 25-bin search. It tests both
  codes with a reproducible disturbance. Fixture 404 still exposes
  a two-code mask on the radio. A synthetic carrier search cannot
  establish identification of four simultaneous radio sources.

## 7. Review and execution

Separate reviewers compared pinned test snapshots and their helpers
with the local standards. They checked both build selectors and
independently verified the combined record checksums. Follow-up review
covered the first addressed burst, the activation signal, exact
fragment identity and the mixed-subframe paging case. Model changes
were investigated separately.

**All 404 native fixtures passed in debug and release.** Each result
requires an exit code of zero, the named fixture pass, the aggregate
pass and zero skipped tests. The replay used the final libraries and
checked shared helper changes. Each mode also passed three contact
refusals and two groups of eight TLS checks.

The isolated project, standards and manual checks passed. The index
matches all 404 tracked native fixtures. The 178 requirement rows
and 147 prioritized selections agree on coverage in both modes.

| Separate comparison | Debug | Release |
|---|---:|---:|
| A02 expiry and observed packet creation | 6/6 | 6/6 |
| A23 Class B SO selections | 4/4 | 4/4 |
| V18 recurring queue | 2/2 | 2/2 |
| V18 extra reservation between finite chains | 0/2 | 0/2 |
| V18 independent finite chains | 2/2 | 2/2 |
| V42 last candidate near and far from shore | 2/2 | 2/2 |

The four V18 failures concern the same missing announcement. For
reproduction, set `MODE` to `debug` or `release` and use the following
commands. The second command checks the extra reservation. Repeat
with `uncoded` in place of `coded` for the other pair.

```sh
audit/conformance-current/check-boundary V18-recurring-coded
audit/conformance-current/check-boundary V18-coded
audit/conformance-current/check-boundary V18-coded --observed
```
