# Disconnected bundle collection

The ship leaves the sensor behind. Shore is still out of reach. For the
next part of the trip, delivery depends on which copy the ship keeps.
Follow one record through both stores before changing the number of copies
the routing policy permits.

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
