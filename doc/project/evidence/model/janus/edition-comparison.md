# JANUS edition comparison

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS source record](../../protocol/janus/standards.md), [U1 plan](../../../../../plan/pending/u1-janus.md)

**Edition A Version 2 governs new checks.** The earlier investigation could identify the release but could not inspect its text. The [source record](../../protocol/janus/standards.md) now identifies the complete 108-page publication. The 2024 promulgation letter on page 3 supersedes the 2017 publication. The comparison below uses the [historical statements](../../standard/nato/anep-87-a-v1/catalog.md), the archived 2024 text and existing fixtures. It does not claim a line-by-line comparison with a second PDF.

| Area | Finding | Effect on evidence |
| --- | --- | --- |
| Baseline | Table I on p. 17 assigns version 4. The captured 2017 vector starts with version 3. | Use version 3 as a negative control by default and as a positive control with `acceptLegacy`. Exercise version 4 positively and independently recompute the CRC. |
| Scheduling | Table I notes select Annexes B and C for version 4 and Annex E for version 3. | Repeat index 35 means 720 s for version 4 and 10 s for version 3. The version 4 sender uses index 2 for a 9 s repeat. |
| Frequency and timing | Table III on p. 25 lists Bands A–E. Band A retains the 11,520 Hz center and 4,160 Hz bandwidth in the historical record. | The 1.1 s abstract baseline remains relevant. Other bands and waveforms need independent evidence. |
| Access | Sections 2.2.1–3 on pp. 26–28 retain the sensing and guard durations used by the fixtures. The 2024 probability equation has disjoint branches ending before C = 8. | Use the printed 2024 equation. Retire the earlier inequality workaround for new checks. The coexistence reference is STANAG 1475. |
| Applications | Annex A identifies classes and Annex D describes individual applications. Section 2.1.10 separately regulates cargo timing. | Revalidate each selected class and type against its own application record. A private wake exchange cannot establish a published cargo format. |

## Interval evidence

The 2024 Annex B and C seconds columns agree with their respective equations for all 256 entries. The Annex C index 10 days column is inconsistent with its 33 s duration. Use seconds. At reservation index 127 the raised 4 on p. 37 is a footnote.

The [coverage ledger](coverage.md) describes the version 4 checks. The optional legacy receiver uses the Annex E anchors and geometric steps, rounded to simulation ticks. It ignores unrepresentable intervals.
