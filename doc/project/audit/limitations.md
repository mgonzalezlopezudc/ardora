# Interpreting known limitations

| Decision | Current limitation | Evidence needed to extend the claim |
|---|---|---|
| Reuse an integrated-branch result | [Framework behavior differs](../../../COMPATIBILITY.md#changes-at-the-framework-boundary), including how noise is summed. The [AIS correction](verification.md) covers silent intervals with background noise disabled. | Run matched inputs on both builds and explain any first difference before accepting the old reference. |
| Claim a newer JANUS profile | The [edition review](../evidence/model/janus/edition-comparison.md) bounds the available normative text. | Verify changed clauses in the new edition and repeat the affected peer checks. |
| Predict modem performance | [Recording qualification](../evidence/model/acoustic/empirical-per-qualification.md) identifies missing independent evaluation data. | Compare the matched profile with independent trials under documented conditions. |

For a new finding record the triggering configuration, observed consequence,
affected revision and closure check. Preserve the earlier observation when
adding a resolution.
