# Change a reference result

![Raising the coastal receiver alters the path. Calculate the received power at both antenna heights.](../../src/chapter-art/photorealistic/before-moving-the-reference.svg)

Yesterday’s reference says the ship should receive more power than it did
today. Updating the number takes seconds. So does losing the one comparison
that might tell you what moved.

Keep both values. Check the antenna position, the path loss and the
recorder’s unit conversion. Change the reference only when an independent
calculation explains the difference.

## From a changed measurement to a new reference

1. Identify the observable, units, window, inclusion rule and source of
   the old value. Record both revisions, build modes, library digests,
   configurations, run numbers and seeds.
2. Run the existing check on the parent and the candidate with matched
   inputs. Locate the first divergent event. Change one input or restore
   the previous behavior to test that explanation.
3. Recalculate the expected value independently. For a tolerance change
   explain the precision or statistical design that justifies it.
   Preserve an unaffected control and check adjacent boundary cases.
4. Present the old value, new value, cause and affected configurations
   for review. Keep the candidate separate until accepted. Change only
   the approved expectations and retain the prior evidence.
5. Rerun the comparison from clean result directories. Record residual
   differences, rejected cases and any unresolved limitation.

## Example decision

A power vector in watts changes after a receiver height correction.
Recompute the slant distance and the link budget at both heights. Compare
an unchanged geometry as a control. If only the unit conversion changed,
the raw watts should agree. A discrepancy in the raw samples still needs
an explanation.

The three synthetic packet-error intervals have a different basis. A
different random stream can change an exact failure count without
invalidating the sampling model. Keep the original bounds for an
unchanged statistical design and investigate stream changes separately.
