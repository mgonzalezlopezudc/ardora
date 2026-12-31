# Administrative endpoint allocation and report return capacity

Two simulated bundle protocol agents (BPAs)
configured with identical or equivalent administrative endpoint identifiers
(EIDs) both consume the same addressed report when each receives a copy.
Reporting is approved for the opt-in simulation with reserved return
capacity. All four report types remain off by default, and deployment
approval remains open.

## Administrative endpoint allocation (BP4-077)

An administrative EID must identify one node. For IPN, the node allocation
is the pair of allocator and node numbers, and service zero denotes its
administrative endpoint. The fixture's first BPA uses `ipn:100.0`, which
expands to the tuple `(0, 100, 0)`. It has application service
`ipn:100.1`. The table compares its allocation with four configurations of
a second BPA. The two test envelopes carry the same destination in packed
and separate IPN wire forms, and each form has its own subject sequence.
[RFC 9171 §4.2.5.2, p. 20](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5.2),
[RFC 9758 §§5.1, 5.7 and 6.4, pp. 11–15](https://www.rfc-editor.org/rfc/rfc9758.html#section-5.1),
[BundleAdminPolicy.test](../../../../../tests/protocol/dtn/BundleAdminPolicy.test)

| Run | Second administrative EID | Second allocation tuple | Second application service | Administrative deliveries, first / second |
| --- | --- | --- | --- | ---: |
| 0 | `ipn:100.0` | `(0, 100, 0)` | `ipn:100.2` | 2 / 2 |
| 1 | `ipn:0.100.0` | `(0, 100, 0)` | `ipn:0.100.2` | 2 / 2 |
| 2 | `ipn:1.100.0` | `(1, 100, 0)` | `ipn:1.100.2` | 2 / 0 |
| 3 | `ipn:101.0` | `(0, 101, 0)` | `ipn:101.2` | 2 / 0 |

The probe submits the fixed envelopes directly to each agent's convergence
admission interface. It correlates the reporter and both subjects with
the receiving agent. In the distinct-allocation controls, the second BPA
retains both envelopes for forwarding and prepares their original bytes for
departure. The duplicate runs demonstrate the effect of a shared allocation
when both copies arrive. They exercise neither contact routing to colliding
EIDs nor a configuration validator across nodes.

Audit the deployment's effective BPA inventory by comparing the assigned
administrative EIDs after scheme-specific normalization. For the IPN values
above, insert allocator zero when omitted and compare the allocator and
node pair with service zero. Different application services on the same
pair still belong to one node. An earlier three-BPA simulation shows unique
addressed delivery for its distinct configurations. BP4-077 remains partial
until the actual allocation inventory has been checked within its
administrative scope. The fixture uses synthetic, single-domain allocations.
[BundleIpnEndpointMatching.test](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test)

## Status report return capacity (BP5-006)

In the dedicated, loss-free UDP fixture, the relay generates its burst before
the return contact opens at 1 s. The three-report mix comprises reception and
delivery for a locally consumed subject and deletion for an unroutable subject.
The four-report mix adds reception of the forwarded subject. The UDP submission
produces no forwarding report. The TCPCL comparison separately observes a
forwarding report when explicitly enabled and a transfer is acknowledged.
[RFC 9171 §5.1, p. 25](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.1),
[BundleReportDefaults.test](../../../../../tests/protocol/dtn/BundleReportDefaults.test),
[BundleTcpReconnect.test](../../../../../tests/protocol/dtn/BundleTcpReconnect.test)

The return contact allows one submission at each 100 ms pacing opportunity
strictly before closure. Each report in these runs is an 87-byte bundle
carried in one modeled 122-byte PPP frame. The 35 bytes of overhead comprise
8 bytes of UDP, 20 of IPv4 and 7 of modeled PPP framing. At 1 Mbit/s the
frame takes 0.976 ms to serialize, or 1.976 ms with the configured 1 ms
propagation delay and an idle link. The pacing opportunities bound the
observed burst even though each frame occupies about 1% of its 100 ms
interval.

| Run | Contact end | Generated | Received | Bundle bytes received | PPP bytes transmitted on return |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0, defaults | 4 s | 0 | 0 | 0 | 0 |
| 1 | 4 s | 3 | 3 | 261 | 366 |
| 2 | 1.2 s | 3 | 2 | 174 | 244 |
| 3 | 1.3 s | 3 | 3 | 261 | 366 |
| 4 | 1.3 s | 4 | 3 | 261 | 366 |
| 5 | 1.4 s | 4 | 4 | 348 | 488 |

Reserve three usable opportunities and 2,928 modeled link bits for the
three-report burst, or four opportunities and 3,904 bits for the
four-report burst. These are exact budgets for the measured report lengths
and overhead. In a release comparison at nanosecond resolution, closing
exactly at 1.2 s or 1.3 s excluded the report due at that time, and closing
1 ns later admitted it. The peer received those last frames after the modeled
contact closed. For the fourth opportunity at 1.3 s, a contact that requires
the whole frame to finish transmission before closure would have to close
after 1.300976 s. Closing after 1.301976 s would also allow the frame to arrive
before closure on this idle hop.

A pacing opportunity occupied by competing traffic reduces the possible
number of report submissions by one in this model of reserved capacity.
Losing any of the four datagrams in the larger burst gives at most three
deliveries in four attempts. Additional capacity alone provides no recovery
without a retransmission or another delivery mechanism. These are analytical
limits. The fixture uses an isolated modeled PPP hop, fixed report lengths,
a single relay and no loss or concurrent traffic on the return hop.

For a deployment decision, RFC 9171 §5.1 requires the risk of excessive
traffic to be deemed acceptable before enablement. BP5-006 remains partial
pending an operator assessment of the enabled report mix, bursts across
reporters, available opportunities, on-link overhead, loss recovery and
competing traffic. The settings exercised here apply to the stated
simulation only.

## Reproduction

From the checkout root, run either fixture in the selected build mode
with matching INET and ARDORA libraries. Both fixtures use runtime
exceptions for their release-path comparisons.

```bash
source ./setenv
mkdir -p out/policy7/tmp
for mode in release debug; do
    for fixture in BundleAdminPolicy BundleReportDefaults; do
        TMPDIR="$PWD/out/policy7/tmp" MODE="$mode" \
            tests/run-test "tests/protocol/dtn/$fixture.test" || exit
    done
done
```

The fixture checks the return PPP transmitter's byte statistic and
the far peer's received reports. To reproduce the additional release
boundary comparison, run the following scratch copy.

```bash
sed 's/1 1.3","1 0.5/1 1.200000001","1 0.5/; s/1 1.4" ! case/1 1.300000001" ! case/' \
    tests/protocol/dtn/BundleReportDefaults.test >out/policy7/BundleReportWireBoundary.test
TMPDIR="$PWD/out/policy7/tmp" MODE=release tests/run-test out/policy7/BundleReportWireBoundary.test
```

The allocation and report fixtures passed four and six runs respectively
in release and debug. The adjacent-tick comparison passed all six
release runs. Changing the expected administrative classification of
the distinct allocator in run 2 triggers the BPA 1 disposition check.
