# Observatory XI · Can a late packet still help?

When a report arrives after a newer reading from the same site, it
cannot make the newest reading any fresher. It can still establish
that two neighbouring instruments were high in consecutive frames.
[Observatory X](../observatoryx/README.md) kept each site's latest
reading. XI keeps a short observation history, then asks what the
gateway should spend to get useful evidence to shore.

Read the [paired results](../../audit/ocean/xi/README.md) or replay
the experiment from the root of a Git checkout with Python 3.11 or
later. The recorded comparison used 3.14.4 and the standard library.
This is a Python event model of X's packet timings and costs. Its
reference rows come from the earlier simulations.

~~~bash
work=$(mktemp -d)
study=showcases/observatoryxi
python3 "$study/test_model.py"
python3 "$study/run.py" "$work/smoke"
python3 "$study/run.py" "$work/full" --full
for file in summary.csv contrasts.csv; do
    cmp "$work/full/report/$file" "audit/ocean/xi/$file"
done
~~~

Smoke checks the 16 development settings against IX's prompt rows.
The full run checks all 640 prompt and 640 variable rows, including
the calendar, high flags, ordered receipt digests, energy and every
day's warning outcomes for all three baseline rules. Give the
[runner](run.py) an empty directory initially. Repeat the same
command to resume complete seed blocks. A changed input, Python
version or Git revision requires a fresh directory.

## Follow a high reading

The [components](model.py) share the identity `(frame, site)`. Each
frame lasts 20 minutes and each site belongs to an 8 × 8 grid.
`SensorField.generate()` reuses [IX](../observatoryix/run.py).
Keep its patch calendar for the scorer and pass only its flags to
`transport()`. The link callback takes frame, site and attempt number
and returns true on successful decoding. By default `IndexedLink`
uses X's draw for the first attempt. A separate retry draw retains
the same spatial dependence within that frame. Pass a different
[link](../acousticsensitivity/channel.py) to test whether an outage
persists across both attempts.

After a one-minute transmission the `Gateway` sees every valid packet
of that batch together. X's indexed priority breaks ties. The gateway
knows the scheduled hold for that frame and the four-minute onward
delay. Each of the following options changes one part of that path.

| Option | Decision |
|---|---|
| `oldest` | Serve sites with no delivered report first, then sites whose latest delivered readings have the earliest generation times. Infer delivery from the known lossless backhaul schedule. |
| `deadline` | Refuse a report if its projected age at shore exceeds 40 minutes. A refusal consumes no place or relay energy. |
| `retry` | Request one repeat from failed senders in priority order, up to the number of open places and only when arrival can still be timely. Transmission starts two minutes after acquisition. |
| `limited` | Reserve 1.5 mJ per admitted report from a 12 mJ daily relay allowance. After eight admissions the gateway discards further requests until the next day. |
| `limited-deadline` | Enforce the deadline before spending the limited relay allowance. |
| `combined` | Enable all four decisions together. |

Every initial transmission and retry costs the site 1.5 mJ, even
on failure. `EnergyBudget` resets the allowance by acquisition day
and device. Relay cost and allowance are sensitivity choices, set
to the price of one IX transmission and eight such transmissions
per day. The relay cost is reported even without a cap. IX's
fixed sensing cost remains 2.1 mJ per sample for all 64 sites and
2,160 frames. Requests for retries assume free, reliable feedback.
A site may have exhausted its energy, or a requested repeat may
subsequently be refused at the relay. The model omits listening,
idle power and contention.

## Reconsider a warning

`detect()` consumes a time-ordered sequence of shore receipts.
The original adaptive rule uses [VIII's decoder](../observatoryviii/decisions.py).
Both new rules trigger on a fresh observation with two fresh
neighbours. With one neighbour, `reconstruct` tests all four
site/frame combinations for the two adjacent frames containing
the arrival's acquisition frame, looking both backward and forward.
The `tolerant` rule accepts three of the four. The [history](model.py)
keeps only evidence at most 40 minutes old for each query. A receipt
can complete an earlier pattern, but the warning time is always the
current receipt time. The 120-minute quiet period remains in force.

For the first seed, `events.jsonl` traces the combined policy with
the tolerant detector in IX's primary setting. Join by site and frame,
then use the attempt number to distinguish retries. Follow a record
from transmission through failure or admission, queue residence,
forwarding and receipt. Warning events identify all the contributing
observations. The per-seed JSON files retain operation totals, receipt
digests, integrated age and one warning delay per day, with null for
a miss. Each `channel-*` row in the summary uses the primary workload
with just the indicated alternative link.
