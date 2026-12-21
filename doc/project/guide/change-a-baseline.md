# Change a reference result

Start with the first differing event. Keep the failing run and its
original expectation while investigating. A new measured value is a
candidate until the mechanism explains why it should change.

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
