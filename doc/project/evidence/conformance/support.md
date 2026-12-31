# Which ARDORA capabilities have direct evidence?

Start with the feature and its operating conditions. For example, AIS
decision I2C-003 belongs to the statement M13716-MODES, which appears in
three features. The Class A entry fixture observes a transition to recurring
autonomous reports. Assigning that result to control and silent mode would
give both features credit for behavior the fixture never exercised.

## Build the review tables

From the repository root, run the following command after
`make check-standards`. It checks campaign inputs and reads the working
tree without starting simulations.

```sh
python3 doc/project/enforcement/campaign.py --support exports/standards-review --export exports/standards-review-register.csv
```

| Table | How to use it |
| --- | --- |
| `features.csv` | Find a feature, its configuration, implementation files, boundaries and proposed next check. Counts refer to distinct decisions within that feature. |
| `mapping.csv` | Filter by decision or feature. Each pair appears once with every linking statement. An unlinked pair lacks an observation through that feature. |
| `evidence.csv` | Match **both** decision and feature. Read the procedure, fixture, run selection, scope and verdict together. Each row represents a path through the campaign. |
| `actions.csv` | Filter by dependency for priority work. Other rows retain selected decisions with partial evidence or pending review. Use the feature table when the decision has no specific next check. |
| `standards-review-register.csv` | Look up any decision by `id`, including excluded and conditional material. Read the trigger, qualification, source and observation history. |

A feature can have several observations for one decision and a decision
can appear under several features. Count unique decision IDs for register
totals. The [campaign](../../audit/campaign/README.md) records the historical
builds and scopes. Source paths describe the working implementation.
Recheck changed behavior before carrying a verdict to another build.

## How to interpret support

The [radio](radio.csv), [underwater](underwater.csv) and [bundle and
maritime](dtn.csv) inventories identify production entry points and
configuration. **Limited** means the model implements a subset with
a documented boundary. **External** means another project supplies
the implementation. For example, the AODV scenario selects INET behavior.
A feature may be marked **implemented** for its whole stated capability
or **absent** when no implementation is available. These assessments
are separate from [verification depth](depth.md).

The [priority table](priorities.csv) routes 39 conditional mandatory
decisions, ten partial mandatory decisions, 20 source questions and two
external reference reviews. Its area suggests where to investigate.
It creates no catalog association. A dependency identifies the first
obstacle, and a decision can have further prerequisites. In particular,
instrumentation for a waveform may require implementing that waveform
before samples can be captured.

For the next Core review, follow the [JANUS detector measurements](../model/janus/core-review.md),
[VDES incomplete periods](../model/vdes/qualification.md#incomplete-puncturing-periods)
and [TCPCL transport boundaries](../model/dtn/core-review.md).
The [mandatory triage](../../audit/campaign/triage.md) distinguishes new
model capabilities from questions that require an authoritative source,
an independent peer or an operator decision. A conditional requirement
becomes a development obligation only when its trigger applies.
