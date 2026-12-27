# Disconnected bundle collection

The ship leaves the sensor behind. Shore is still out of reach. For the
next part of the trip, delivery depends on which copy the ship keeps.
Follow one record through both stores before changing the number of copies
the routing policy permits.

[When a relay loses its shore contact](#when-a-relay-loses-its-shore-contact)
compares an early route change with a second submission from the retained
source copy.

[Two-of-three recovery](ERASURE.md) demonstrates how a relay can
recover after a crash and deliver a complete observation when only two
of three bundles fit the next contact.

A synthetic source generates one opaque record at 1 s. The first UDP contact opens at 5 s. A relay stores the bundle and has a later contact to the sink from 25 s. Each contact defines local submission times. The independent physical transmission path is IPv4 over wired PPP.

Run from this directory after [building ARDORA](../../README.md#build-ardora).

The four `Collection` policies offer the same observation on the same pair
of PPP links. Static uses one configured next hop. Blind replicates at
each outgoing window. Spray starts with four credits and permits two
attempts per offer. Scheduled reads the directed CSV and budgets IPv4
and UDP bytes at 1 Mbit/s with 1 ms predicted propagation. Its local
submission consumes the opportunity even if the downstream link loses
the packet. PPP framing adds seven bytes to each actual transmission.

The `Late` variants move the second contact from 25 s to 42 s. Expiry
is at 41.001 s. Only Scheduled can avoid sending to the relay at 5 s
using this information. Acknowledgments in Spray are counted separately
from data submissions, which include its 24-byte credit envelope.

![The late contact opens after the bundle expires.](doc/figures/late.svg)

```sh
cd showcases/dtncollection
for policy in Static Blind Spray Scheduled; do
    for suffix in "" Late; do
        config="Collection${policy}${suffix}"
        ardora -u Cmdenv -c "$config" -r 0
        python3 summarize.py "results/$config-#0.sca" --horizon-seconds 45
    done
done
```

```sh
cd showcases/dtncollection
ardora -u Cmdenv -c Delivered
ardora -u Cmdenv -c Expired
python3 summarize.py results/Delivered-#0.sca
python3 summarize.py results/Expired-#0.sca
```

In `Delivered` the sink receives the reading at 25.001752 s. The source and
relay each submit a 59-byte bundle. One byte holds the reading. The other 58
bytes belong to the bundle format. UDP and IPv4 add 28 bytes and the model
adds 7 bytes for PPP framing.

In `Expired` the source still submits 59 bytes. The relay sees the bundle
expire before its next contact. The two retained copies expire independently.
Compare bytes submitted, bytes expired and peak storage on each leg. With no
delivery the summary shows zero age coverage and leaves mean age undefined.

The summary joins the accepted and delivered identity for the configured source. It measures data age from the actual generation tick, recorded with the local request, over the covered part of the 30 s run. The accepted DTN timestamp and sequence identify the bundle. This is the bounded research profile with static routes and a local UDP convergence layer. [Profile scope and verification](../../doc/project/evidence/model/dtn/coverage.md).

## When a relay loses its shore contact

From this directory, run `python3 check_withdrawal.py --mode release`
or choose the matching debug build. The checker prints a fresh directory
for the logs, scalar and vector results. To inspect one passage, run
`ardora --release -u Qtenv -f withdrawal.ini -c WithdrawalRecovery -r 0`.

The [plan](withdrawal.csv) offers three directed contacts. The sensor
can hand the reading to the relay at 5 s, the relay can reach shore at
25 s and the sensor has a direct opportunity at 35 s. The 59-byte
bundle carries the same reading in every run. Compare
[who receives each notice](withdrawal.ini) with the observed outcomes.

| Configuration | Who learns that `deliver` is unavailable | Sensor sends at | Shore arrivals | First application delivery |
|---|---|---|---:|---|
| `WithdrawalBaseline` | Nobody, the plan holds | 5 s | 1 | 25.001752 s |
| `WithdrawalEarly` | Both at 3 s | 35 s | 1 | 35.001752 s |
| `WithdrawalUnknown` | Relay at 12 s | 5 s | 0 | None |
| `WithdrawalDisabled` | Both at 12 s, recovery off | 5 s | 0 | None |
| `WithdrawalRecovery` | Both at 12 s, recovery on | 5 and 35 s | 1 | 35.001752 s |
| `WithdrawalFalseAlarm` | Sensor at 12 s | 5 and 35 s | 2 | 25.001752 s |
| `WithdrawalExpiry` | Both at 12 s, lifetime reduced to 30 s | 5 s | 0 | None |

In `WithdrawalEarly` the source selects the direct contact before
submitting anything. In `WithdrawalRecovery` the source instead spends
an extra 59 bundle bytes, or 94 bytes with IPv4, UDP and PPP framing.
It keeps the original creation timestamp and lifetime. At 1 Mbit/s the
frame takes 752 microseconds to serialize, followed by 1 ms propagation.

The network vectors `submissions` and `arrivals` count every hop. The
table counts arrivals only at shore. Inspect `receiver.app[0].agent`
for duplicate suppression. The scenario supplies local notices through
ScenarioManager. It models neither notification traffic nor discovery
of an unannounced failure. The [native fixture](../../tests/protocol/dtn/bundle-scheduled-routing.md#contact-withdrawals)
checks exact wire bytes and timing boundaries.
