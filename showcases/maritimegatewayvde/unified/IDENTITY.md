# Which transmission did shore confirm?

In `SurveyRetry`, source 512 submits the same temperature twice. The gateway
sends the first copy by UDP at 64 s and the second over terrestrial VDES at
66.001024044364 s. Shore has already received both copies when the first
UDP receipt reaches the gateway at 67.00001914 s. That receipt belongs to
attempt 1. Only the receipt at 69.052519809433 s confirms attempt 2. Shore
counts one unique observation and one duplicate.

Run the nine [configurations](identity.ini) from the ARDORA root. Use two
new output directories. Each contains per-hop bytes, timing, received
acknowledgments and the scalar counters used by the checker.

```bash
source ./setenv
python3 showcases/maritimegatewayvde/check_identity.py --mode release --output /tmp/identity-release
python3 showcases/maritimegatewayvde/check_identity.py --mode debug --output /tmp/identity-debug
cmp /tmp/identity-{release,debug}/results.json
```

## Wire profile and assumptions

Set `surveyOffers` at the source and `surveyRecords = true` on both the
gateway and shore sink. Use an adaptive gateway with UDP `feedbackPort`.
All three settings are opt-in. The original source, sink and 21-byte
acknowledgment remain the default.

Each semicolon-separated offer starts with a strictly increasing nonzero
32-bit attempt number followed by groups of epoch, sequence, acquisition
time in nanoseconds and temperature in millidegrees Celsius. One offer
creates one packet. The input source controls the retry schedule explicitly.
The example uses the fixed identity clock mapping (domain 1, mapping 1).
Each batch begins with an oldest item and contains distinct identities.

| Offset | Network-order field |
|---:|---|
| 0 | Existing 23-byte transport header. The first item's source and creation time are retained. The upper and lower halves of the 64-bit sequence carry its epoch and sequence. |
| 23 | Four-byte attempt ID shared by all items in this transmission |
| 27 | [Version 2 batch](../../../src/ardora/applications/observatoryfleet/Observation.h) with one-byte version, one-byte count and 36 bytes per reading |

This gives 65 bytes for one reading and 101 for two. The terrestrial VDE
limit is 217 bytes, enough for five readings. The source sends via optical
UDP. The return link carries the complete transaction with type byte 0x82
in place of 0x01. The gateway compares the full bytes and checks sender
address, port and deadline. This costs the same application bytes as the
forward message. It binds the reply to its exact batch without assuming a
collision-free short checksum.

On a later attempt for the same first item the gateway replaces the old
pending transaction. Distinct epochs retain independent pending entries.
Shore keeps a ledger for the entire run keyed by source, epoch and sequence
for every item. The gateway limits live feedback entries by
`feedbackCapacity`. The finite replay does not test bounded shore storage,
attempt wrap or distributed retry scheduling.

## Evidence

| Control | Required outcome |
|---|---|
| Epoch, individually and batched | Attempts overlap. The first epoch's replay while the second is pending is ignored. Both epochs succeed once. |
| Retry, individually and batched | A delayed acknowledgment for the superseded UDP handoff is ignored. Terrestrial VDE confirms the retry. Each item contributes one unique and one duplicate receipt. |
| Conflict, individually and batched | Changing one temperature byte without changing identity produces a conflict, no second acknowledgment and a gateway timeout. |
| Atomic | An unseen item before a conflicting item in one batch stays uncommitted. |
| Malformed | The gateway rejects a repeated identity in one offer. Shore rejects another offer with a future-dated second item. |
| ReturnUdp | The existing single-record profile still confirms one delivery. |

The checker independently encodes expected bytes and compares source,
admission, handoff and sink traces. It changes each retry log in memory to
mark the stale receipt successful and requires that altered result to fail.
These are synthetic packet-path controls for the local record format.
