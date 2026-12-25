# Review a change or audit a model

A change fixes the final delivery count. Has it also preserved
the forwarding decision? A relay that sends a second copy can
produce exactly the same unique count at the sink. Compare the
relay's transmissions as well as the sink's receipts.

Record the base and proposed revisions, INET dependency, optional
features and local edits. For an audit, state the supported profile
and the behaviours the review leaves open.

## Trace the claim

1. Find the user-visible promise and the [requirement](../requirement/scope.md)
   it serves. Read the model assumptions before inspecting the patch.
2. Follow the production path through the selected NED types, state changes,
   callbacks and receiver. Check defaults, cancellation, same-time events,
   restart and ownership where relevant.
3. Pick a [domain control](../domain/review.md). Compare the same input on
   the base and proposed versions. For a fix, demonstrate the old failure,
   the corrected observation and an adjacent case that stays unchanged.
4. Review the [evidence class](../rule/scientific-modelling.md), configuration,
   units and reduction independently. Check that the demonstration or test
   would fail if the claimed behavior disappeared.

## Decide what to report

For each finding give the location, triggering input, expected and observed
events, effect on the conclusion and a way to reproduce it. Distinguish a
confirmed defect from a missing check or an unresolved modelling assumption.
Flag problems that invalidate a reported result before presentation issues.

When an expected result changes, keep the old comparison, explain the first
causal difference and run an unaffected control before accepting a new
reference. Preserve prior measurements with their original revision.

In a change description, list independent behavior changes, compatibility
effects, checks actually run by mode and remaining uncertainty. For a
subsystem audit, map each supported claim to its strongest check and record
open findings with the evidence needed to close them. A missing mapping
is a reason to investigate coverage.
