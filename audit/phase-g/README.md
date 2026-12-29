# Follow-up tests for 24 bounded findings

The [earlier assessment](../phase-b/requirements.csv) records the gaps as
they stood at Phase B. The [18 VDES comparisons](vdes/README.md) and six
checks below revisit each opportunity. A discriminating rejection test
can establish a profile boundary even when the corresponding feature
remains unsupported. The protocol implementations are unchanged.

| ID | What the fixture distinguishes | Limit |
|---|---|---|
| A17 | The [entry probe](../../tests/protocol/ais/M13716AisIntentionalMobileSlotReuse.test) leaves only the last slot available, then blocks that slot too and checks for a deferred radio start. | The final reservation precedes selection. This does not exercise a conflict arriving after a choice. |
| A24 | The [slot reuse probe](../../tests/protocol/ais/M13716AisIntentionalMobileSlotReuse.test) reconstructs the eligible set for each of three maps and checks 128 ordinary starts per map against equal probabilities using a chi-square statistic with three degrees of freedom and a cutoff of 16.266. | Seeds repeat across maps. Each screen concerns a fixed map and cannot establish independence. |
| A27 | The [expiry probe](../../tests/protocol/ais/M13716AisAssignmentExpiry.test) measures from the first assigned transmission to the first autonomous transmission in 64 runs. The empirical distribution screen uses a Dvoretzky–Kiefer–Wolfowitz bound at 0.001 and allows six seconds for an opportunity. | This interval includes scheduling delay. The timer draw itself is unobserved. |
| B15 | The [store test](../../tests/unit/BundleStore_1.test) preserves a valid held copy when a duplicate fails its payload CRC, then checks that expiry invalidates dispatch and yields the eligible report subject exactly once or none with reporting disabled. | A corrupt duplicate has no authority to remove a separately accepted copy. |
| B19 | The [encoding test](../../tests/unit/BundleEncoding_1.test) contrasts plain fragments with a checked private block of type 200 on both fragments with replication requested or only on the first without replication. | Both extension-bearing forms remain unsupported and unvalidated. Positive replication and reassembly of unknown blocks remain open. |
| T09 | The [session peer](../../tests/protocol/dtn/BundleTcpSession.test) observes three acknowledgements through byte 57 before the fourth segment completes a 59-byte transfer. With one byte of storage the final response refuses it for insufficient resources. A matched control succeeds. | This tests cumulative acknowledgements and late refusal on a passive connection. |

## Local verification

Both release and debug passed the 400 slot-reuse and entry runs, 64
assignment-expiry runs, both bundle unit fixtures and all 50 TCPCL
session cases. The [VDES record](vdes/README.md) lists its own checks.
Running `python3 audit/phase-b/check.py` reconciles the two tables with
the earlier inventory and rejects missing, duplicate or unexpected IDs.
This check verifies the inventory. The native fixtures establish the
reported behavior.
