# ANEP-87 Edition A Version 2 statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** ANEP87-AV2-* · **Stands on:** [JANUS source and profiles](../../../protocol/janus/standards.md)

This catalog covers the selected logical packet, timing and access rules. Page numbers count physical PDF pages. A statement identifies a requirement, permission or recommendation. Execution evidence belongs in the [coverage ledger](../../../model/janus/coverage.md).

## ANEP87-AV2-BASELINE

Section 2.1.1 and Table I, pp. 16–17. The current baseline carries 64 bits. Bits 1–4 encode version 4. Bits 5–8 carry mobility, schedule, Tx/Rx and forwarding flags. Bits 9–16 select a user class, 17–22 an application, 23–56 application data and 57–64 the CRC. When bit 6 is clear the schedule interpretation is inactive. An Annex A class assignment alone does not define an Annex D application.

## ANEP87-AV2-CODING

Sections 2.1 and 2.1.3–4, 2.1.6 and 2.1.8, pp. 15–23. Append the CRC before
coding. Prepend eight zero inputs, apply the two rate-1/2 code generators
and interleave the 144 outputs with stride 13. Select one of each pair
of tones using the coded bit. Generate the 12-column rows modulo 13,
starting at column (1, 2, 4), including the first 32 pairs for the
preamble. Discard the flush contribution during decoding. The §2.1.3 example
starts after the 16 coded flush bits. Number the pairs from 0 to 12
as in Table II and the §2.1.6 preamble example.

## ANEP87-AV2-CRC

Section 2.1.2, p. 17. Compute the eight-bit CRC on the preceding 56 bits with zero initialization and polynomial x⁸ + x² + x + 1. Distinguish correct CRC generation, preservation of a received bad CRC and the receiver's integrity decision.

## ANEP87-AV2-SCHEDULE

Table I and notes, p. 17, §2.2 paragraph 2, p. 26, Annexes B and C, pp. 35–40. With bit 6 set, bit 23 selects reservation (0) or repeat (1). Bits 24–30 encode index i. For packet version 4 and higher, take the following durations in seconds. This timing rule alone grants no permission to accept unknown packet versions.

| Mode | Split i into exponent e and mantissa m | Duration |
| --- | --- | --- |
| Reservation | Divide by 16, taking quotient and remainder | ((m + 16) × 2ᵉ − 14) × 4/25 |
| Repeat | Divide by 32, taking quotient and remainder | (m + 1) × 60ᵉ × 3 |

A peer treats the indicated time slot as busy after decoding the announcement. The repeat interval locates a future transmission slot. It does not reserve every intervening slot. Use the seconds column. Annex C index 10 gives 33 s, inconsistent with the printed conversion to days.

## ANEP87-AV2-TIMING

Sections 2.1.3–4, 2.1.7–8 and 2.1.10–11, pp. 18, 22–26, Figures II–III and Table III. At the baseline rate one chip lasts 26 divided by bandwidth in hertz. Band A has center frequency 11,520 Hz and bandwidth 4,160 Hz. A 32-chip preamble immediately precedes 144 encoded and interleaved symbols. Without tones or cargo this gives 0.2 + 0.9 = 1.1 s. The five listed bands are alternatives. Band B has a strong recommendation to omit cargo and clear the schedule flag.

## ANEP87-AV2-WAKE

Section 2.1.5, p. 19. Optional precursor tones occupy four chips each at the lower band edge, center and upper edge, consecutively. They should end 0.4 s before the preamble. Use is recommended for reservations so sleeping receivers can learn the occupancy. A separate logical wake packet cannot demonstrate this waveform.

## ANEP87-AV2-CARGO

Section 2.1.10, pp. 24–25 and Annexes B and D. Reserve sufficient time in the preceding baseline. Cargo follows the last baseline chip without a gap and continues the hopping sequence. Encode and interleave it separately, using baseline methods unless the published application specifies otherwise. Emergency communications may reserve index 127 without carrying cargo.

## ANEP87-AV2-ESTIMATE

Section 2.2.1, pp. 26–27. Before ordinary access, sense the full band immediately before transmission for at least 352 chips to estimate background power. A longer history is permitted. The method is open. Faster tracking during silence than during busy periods is recommended.

## ANEP87-AV2-BUSY

Section 2.2.1, p. 27. In a 16-chip observation window, in-band power more than 3 dB above the estimate indicates busy energy, including other systems. Equality alone does not trigger this rule. An idle sender may transmit immediately if no other restriction applies.

## ANEP87-AV2-BACKOFF

Sections 2.2 and 2.2.2, pp. 26–28. Scale sensing windows and contention slots with the baseline chip duration. After a busy observation continue sensing until idle. Start the contention count C at 1. In eligible 176-chip slots the transmission probability is 1/(1 + 2^(C−2)) for C = 1–3 and 1/5 for C = 4–7. Increment at most once per slot containing busy energy. Drop the attempt at 8 and reset to 1 after electing to transmit.

## ANEP87-AV2-GUARD

Sections 2.2.2–3, pp. 27–28. When the band overlaps underwater telephone use, including Band A, avoid the first slot following a busy slot. The recommended separation is at least 176 chips after the last busy condition. STANAG 1475 replaces the earlier coexistence reference.

## ANEP87-AV2-EMERGENCY

Section 2.2 paragraph 3, p. 26. Emergency transmission may bypass ordinary channel access. This permission does not dictate queue order, interruption of an ongoing transmission or cancellation of a pending appointment.

Detailed modulation, coding, interleaving, frequency hopping, chip windowing, timing multipliers and individual application formats require separate statements before claiming those capabilities.

## ANEP87-AV2-008-50

Annex D Table XXV, pp. 72–73, with Table I and Tables XXVI–XXVII.
A schedule-free class 8 type 50 request places ten flags at 23–32,
including AIS at 26, WMO1 at 27, WMO3 (BATHY) at 29 and VELO at 32.
Physical configuration takes 33–36, sound velocity 37–44, time 45–54
and channel model 55–56. The baseline CRC covers all 56 information bits.
See the [interpretation of p. 74](../../../protocol/janus/standards.md#optional-offshore-environmental-request).

## ANEP87-AV2-ANNEXD

Annex D, PDF pp. 41–104. The class and application type select the field
layout. For applications with cargo, read the reservation together with
the application length or contact count. In D.000.01–05, D.002.08 and D.011.01–04,
reserve time for the complete cargo. For replies in D.011.03–04, a clear
coding indicator denotes success and a set indicator denotes failure. The baseline CRC identifies
the original request in linked responses. See the [application profile](../../../protocol/janus/standards.md#annex-d-applications)
for conflicting table entries and local exchange policy.

## ANEP87-AV2-LEGACY

Table I notes on PDF p. 17 and Annex E on p. 107 distinguish version 3
intervals from version 4. Interpret the interval index in the received
version before deriving the time during which the channel is reserved.
