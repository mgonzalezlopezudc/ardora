# What the current native checks can detect

Three changes that previously passed the AIS tests now cause failures.
Omitting a bad frame could masquerade as correct rejection in two fixtures.
The regional recorder check accepted a count of 10 when it expected 1.
The revised checks require the bad bits at the receiver and compare the
complete recorder output.

## Scope of the review

The [earlier index](tests.csv) identifies 405 fixtures. All 405 SHA-256
values match the files at `cd91aefa`. At `fe78e844`, 34 files had changed
and two had been added. Three reviewers examined the 28 changed AIS
files in separate groups. A separate review covered the other eight files.
The revisions below also change the Class A entry and optical gain checks.
The [refresh table](fixture-refresh.csv) identifies the resulting 38
paths, their selections, the observed behavior and the remaining limits.
The other 369 fixture files still match the earlier index.

This review covers the differences and targeted counterexamples. It
retains the [original requirement decisions](requirements.csv) for their
recorded profiles. A successful replay cannot extend the 170 covered
requirements to new profiles. Uncoordinated sharing (V55) remains partial.
The exact recorder vectors are local regression references. They cannot
resolve U01 without the licensed NMEA definitions.

## AIS receivers and responses

The [scripted transmitter](../../tests/protocol/ais/fixture/ScriptedAisRadio.ned)
replaces the unused listening branches of traffic generators in 22 fixtures.
It forwards the same transmit input to a scalar AIS transmitter with an
eight-bit ramp, or three bits when carrier sensing is selected. The vessel
or shore station under test keeps its own receivers. The daily report test
uses a separate transmitter only for the two blocking cases. Successful
outcomes do not establish that every internal event occurred in the same order.

| Deliberate change in an isolated copy | Prior release result | New comparison |
|---|---|---|
| Omit the bad command at 130 s and keep the good one at 180 s | Passed | [Both command bit strings](../../tests/protocol/ais/M13716AisCrcRejectedCommands.test) must leave the receive radio in order, without a radio error. Only the valid command reaches the decoded report observer. |
| Omit the damaged Message 8 while preserving all good traffic | Passed | [All six radios](../../tests/protocol/ais/M13716AisBinary8ApplicationReception.test) must deliver the exact damaged bits once to their respective MACs. |
| Change the unsupported-band count from 1 to 10 | Passed | [The recorder comparison](../../tests/protocol/ais/M13716AisGmskRetune.test) requires a single matching scalar with value 1 and two complete channel B sentences, including checksums and line endings. |

The extended [Class A entry test](../../tests/protocol/ais/M13716AisClassAEntry.test)
retains seeds 0–4 at 180 s. Seeds 5–8 each run for an hour at 0 and
14 m/s. After the first three minutes, every complete minute must contain a
physical Message 1 departure from the configured ship on each channel.
This gives 912 minute-channel checks in eight runs per build. It detects a
sustained loss of reporting. A single missed report can still pass, and
departure does not imply reception at a distant station.

## Independent optical comparison

The [OptoCOMM fixed-modem sea trial, section V-A and Table II](https://arpi.unipi.it/retrieve/handle/11568/958765/400481/OptoCOMMcomplete_4.pdf#page=7)
reports received signal powers of −11.5, −22.4 and −27.0 dBm at 2.5, 5 and
7.5 m. The 10 m signal power was estimated and is excluded. These are signal
levels, separate from the reported background illumination.

For an aligned far-field link, ARDORA multiplies inverse-square spreading
by exponential extinction. Doubling the distance from 2.5 to 5 m accounts
for 6.021 dB of the 10.9 dB drop through spreading. Assigning the remainder
to a single extinction coefficient gives 0.44941 per metre. The
[optical fixture](../../tests/unit/OpticalPathLoss_1.test) uses that coefficient
and the 5 m level to project the 7.5 m power from the ratio of two simulated
gains. The beam angle and aperture cancel. A reference area of 1 cm² keeps
all three distances within the model's far-field domain.

The projection is **−30.80 dBm, 3.80 dB below the reported level**. This
is a retrospective check at a distance omitted from the fit, within one
campaign. Variable conditions and alignment could affect that difference.
There is no independent deployment sample or acceptance tolerance here.
The fixture guards the numerical calculation. It cannot certify optical
packet loss, receiver sensitivity or a modem error curve.

## Deliberate implementation faults

All four unchanged control fixtures passed in each mode. The same fixtures
detected all five individual faults in both builds. A detection requires the
expected diagnostic and a nonzero harness exit. A compilation failure, a
generic exception or a skipped control cannot qualify. The
[reproduction commands](../../tests/maritime/README.md#check-whether-a-defect-is-detected)
use private copies of the ARDORA build. No production source edits are
needed in the checkout.

| Changed behavior | Observation that rejected it |
|---|---|
| Schedule the JANUS repeat 1 ns late | [Scheduled service](../../tests/protocol/janus/JanusScheduledService.test) rejected the departure times in its first case. OMNeT++ stopped the remaining cases on this failure. |
| Keep the last of two equally strong satellite preamble peaks | [Bulletin detector](../../tests/unit/VdeSatBulletinDetector_1.test) rejected the winner at the exact threshold. |
| Flip the low bit of the first VDE payload byte | [Gateway](../../tests/protocol/maritime/MarineVdeTerGateway.test) could not match the radio payload to a source observation in cases 0, 2, 4 and 6. |
| Report success after exhausting acknowledgment retries | The gateway rejected the sender result in case 6 despite repeated shore receptions. |
| Multiply the recorder's unsupported-band count by ten | The regional recorder comparison read 10. The runner now preserves the post-run diagnostic before deleting the generated files. |

These five faults were chosen for observability. The detection rate cannot
be extrapolated to arbitrary implementation errors. The two missing-frame
experiments above alter the inputs to the fixtures and are separate from
the five implementation changes.

## Local verification

On 26 December 2026 the working tree based on `fe78e844` produced a
passing result for every indexed fixture in both builds. The path and
SHA-256 checks covered all 407 files. Each fixture had a named pass,
zero skips and a successful runner exit in the accepted run.

| Selection | Release | Debug |
|---|---:|---:|
| Unit | 41/41 | 41/41 |
| Module | 86/86 | 86/86 |
| Protocol | 280/280 | 280/280 |
| Separate receiver references | 6/6 | 6/6 |

Release passed in one complete run after the edits. Debug combines
the full selection with focused reruns. Editing `tests/run-test` while
it was executing caused five debug shell errors after simulation success.
Binary 8 ITDMA, Class B SO congestion, Class B CS sensing, Class A entry
and Class A static reporting all passed again with the runner held fixed.
The updated optical check also passed separately in debug. The earlier
supplemental DTN campaign was outside this replay.

The [workflow](../../.github/workflows/verification.yml) selects both
complete builds for model, scenario, test, build and CI changes because
several suites share radios and network definitions. An unavailable base
commit also triggers both builds. The [selection tests](../../tests/validation/test_native_selection.py)
ran locally. GitHub Actions execution and its elapsed time remain unverified.
