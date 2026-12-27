# A reading and a task auction on the acoustic link

A 36-byte temperature observation from instrument 512 reaches the sink through
all four combinations of native link and routing protocols. In a separate
experiment eight vehicles bid over the same UWAN group service. When the
first winner misses the award, the authority waits for the lease to expire
and accepts a completion from vehicle 2.

## Run and compare

From the repository root, use new output directories. Both modes use seed 0,
run 0 and nanosecond simulation ticks.

```sh
source ./setenv
make MODE=release -j4
python3 showcases/nativeocean/check.py --mode release --output /tmp/native-release
make MODE=debug -j4
python3 showcases/nativeocean/check.py --mode debug --output /tmp/native-debug
diff -u <(sed '/"mode":/d' /tmp/native-release/results.json) \
        <(sed '/"mode":/d' /tmp/native-debug/results.json)
```

The [checker](check.py) requires 41 completed simulations, five specific
initialization failures and the [policy boundary checks](policy_test.cc).
It verifies received bytes independently with Python's big-endian struct
packing and changes a source ID in a copy of the trace to check the oracle.
Compare every recorded result exactly, including times, counts and integrated
radio energy. Each case retains the log and each completed run its OMNeT++
scalars and vectors.

## Which pairs carry the observation?

The two radios are 90 m apart. At 1,500 m/s the final bit arrives 60 ms
after transmission ends. The source offers one reading at 20 s. The table
uses a 35 s horizon, a 52,800 bit/s modem and 264-byte interface MTUs.
Control time sums transmitted airtime across stations, including route,
feedback, discovery, reservation and synchronization traffic. Radio energy
integrates both INET power vectors through 35 s and divides by the one
unique receipt. These figures exclude motion, computation and charging.

| Interface and policy | Arrival (s) | Control (s) | DATA retries | Radio J per receipt | Two-source Jain index |
|---|---:|---:|---:|---:|---:|
| UWAN, VAPR | 21.208939394 | 3.376818 | 0 | 2.338719 | 1 |
| UWAN, EEDBR | 21.208939394 | 3.376818 | 0 | 2.338719 | 1 |
| R-MAC group mode, VAPR | 23.609999001 | 1.640000 | 0 | 3.838000 | 1 |
| R-MAC group mode, EEDBR | 23.609999001 | 1.690000 | 0 | 3.848000 | 1 |

The four `Fair` trials use two sources, each offering one packet, at 20 s
and 25 s. Each delivers its own identity once. Jain's index is the squared
sum of delivery counts divided by twice their sum of squares. This staggered
control says little about fairness under sustained contention. UWAN has no
DATA acknowledgment or retry service. Its feedback replaces a scheduled
SYNC of identical size. R-MAC's group mode keeps the receiver on to support
overhearing, which contributes to the energy difference.

## Follow the protocols

[OceanStation](NativeOcean.ned) connects [NativeOceanRouting](../../src/ardora/networklayer/oceanrouting/NativeOceanRouting.cc)
to the INET link-layer dispatcher. The network module selects `wlan0` with
`InterfaceReq`, names the protocol with `PacketProtocolTag` and uses
`MacAddressReq` for the first candidate or broadcast. The receiving MAC
sets `InterfaceInd`, `MacAddressInd` and protocol and dispatch tags.
Both paths use the interface queue, a half-duplex GenericRadio, raw bytes and
the dimensional acoustic medium. Application tags stay local.

* The `payloadIn` and `payloadOut` gates accept and return byte-aligned INET
  packets. The immutable [reading](../../src/ardora/applications/observatoryfleet/Observation.h)
  has a separate network envelope. Its 32-bit origin, boot and sequence
  identify transport duplicates. Increase the boot epoch before reusing a
  sequence. The header occupies 48 bytes plus four per candidate. Thus
  one candidate leaves 212 bytes for the payload. Both `Mtu` controls
  transmit all 264 bytes and both `Oversize` cases reject a configured
  extra byte. With 32 candidates the maximum is 88 bytes. A beacon needs
  37 bytes plus four per heard neighbor. Clock frames occupy 38 bytes.
  Integers use big-endian byte order. No IP or fragmentation is involved.
* The `groupIn` service broadcasts one hop. `groupOut` prepends the
  transmitter's four-byte node ID to the received application body.
  This service uses a 14-byte network header. The legacy IPv4-only
  R-MAC interface fails the pairing check in `InvalidRmac`.
* [UWAN](../../src/ardora/linklayer/oceanmac/Uwan.cc) adapts the
  [schedule-learning experiment](../oceanmac/README.md). Every frame
  advertises the local interval until the next opportunity. A receiver
  predicts arrival from the last frame and widens its margin after a
  miss. `Hello` skips one opportunity, causing one miss and one HELLO
  response. `LateJoin` adds a 35 ppm newcomer at 3 s. `Guard` shifts one
  conflicting slot, advertising the change before sending DATA. The fixed
  43-byte header reserves room for four missing MAC addresses. A four-byte
  CRC, 264 padded bytes and 12 PHY bytes bring the total to 323 bytes.
  Three 1 s cycle slots accommodate the 48.939394 ms frame, a 150 ms
  propagation allowance and two 5 ms margins. Five slots fail this budget.
  Choose distinct phases and check actual geometry separately.
* [R-MAC](../../src/ardora/linklayer/oceanmac/RMac.cc) retains the
  [ND, ACK-ND, SYN and reservation exchange](../rmac/README.md).
  With `serviceModule` enabled, broadcast control leaves at a listen
  window close when permitted. DATA uses a single-frame reservation for
  candidate zero. Other candidates can hear that DATA (`RmacOverhear`).
  A 54-byte control plus the PHY header takes 10 ms. GROUP and DATA add
  264 padded bytes for a total of 50 ms. Three 250 ms slots per setup
  round cover three 10 ms replies with tick gaps and 200 ms propagation.
  A 210 ms slot fails. `Leave` and `Rejoin` rerun discovery every 40 s,
  with a quiet interval for pending reservations. Removing the sink leaves
  the second reading without a route. After rejoining it receives reading 3.
* [MU-Sync](../oceanaccess/musync.md) shares its [two-pass estimator](../../src/ardora/applications/oceanaccess/MuSyncFit.h)
  with the native service. A single reference collects three replies.
  Both endpoints timestamp actual departures after queuing, and receptions
  at the final bit. Equal padded airtime on the two legs keeps the delay
  estimate symmetric. The fit compensates a 250 ms offset and +20 ppm
  drift, then remains usable until its configured expiry. The R-MAC DATA
  timer follows the INET SettableClock. Physical reservation bounds,
  discovery rounds, packet age and beacon age use simulation time.
  UWAN's schedule has its own constant rate. These are explicit timing
  assumptions, including a common time basis for observation freshness.
* The first R-MAC grant targets 23.5 s with a 2 ms guard. `Forward` and
  `Backward` shift its departure by approximately 1 ms. `Across` steps
  from 23.499 s past the target and sends once at 23.499 s. `Outside`
  would move the transmission outside the receiver window, so the sender
  cancels, renegotiates and sends once on the new grant. `Expiry` ends
  clock validity at 23.46 s and disables retries. The granted interval
  stays empty until a later clock acquisition. `QueueExpiry` instead
  expires the packet while the handshake is in progress.

## When does a relay forward?

Both [routing mechanisms](../oceanrouting/README.md) use timestamped
pressure and energy observations. More recent neighbors replace older
ones, with lower ID breaking an exact timestamp tie. The 31, 32 and 33
neighbor controls retain 31, 32 and 32 entries. No peer position lookup
is needed. Depth and residual fraction are synthetic local inputs in
these controls. Sensor estimation and storage coupling remain separate.

* VAPR uses sink sequence, minimum hop count, upward tie preference and
  a mutually hearing candidate cluster scored by expected depth progress.
  `Valley` descends from 100 to 120 m before turning upward. EEDBR
  requires shallower receivers and finds no route in `Void`.
  `MovingSink` changes the advertised depth while the sink moves.
  `Departed` loses a moving relay and `Depleted` advertises zero energy.
* EEDBR sorts shallower candidates by descending energy, then depth and
  ID. Candidate zero forwards immediately. Later candidates wait for
  two raised to their zero-based rank plus the depleted fraction, in
  units of `holdSlot`. `Suppression` cancels a secondary hold on
  overhearing. `LastRank` advertises eight eligible peers but encodes
  only seven. Six become unavailable after advertising. Rank 6 waits
  64 s, then forwards. Rank 7 would wait at least 128 s, exceeding the
  120 s duplicate lifetime. `ExpireInHold` ages out the downstream
  route during that same hold and sends no second DATA. The sender
  reserves a full energy term before scheduling. Both the hold and
  actual departure recheck candidate availability, age and suppression.
  The default hop budget is eight.
* The origin numbers contiguous offers within 16-offer windows. DATA
  advertises the cumulative count, including earlier lost offers.
  Sinks return the received ordinal and count. Each node merges the
  ordinal set per source, boot and window before relaying feedback,
  so overlapping reports count once. The previous known receipt ratio
  sets the probability of suppressing a later duplicate. `Restart`
  changes the transport epoch before reusing a sequence while feedback
  is in flight. The policy test adds reordered and overlapping reports.
  These short trials retain the feedback windows for the run.

## Eight vehicles, one authority

[OceanAuction](../../src/ardora/applications/oceanaccess/OceanAuction.cc)
uses the UWAN group service and the [mission bid and lease rules](../../src/ardora/applications/observatoryfleet/Mission.h).
The authority announces task 42 and a 20 s berth wait. Vehicles derive travel
and uncertainty from synthetic long-baseline range observations in local
north, east and down metres. They transmit report age, travel, return
reserve, contact window, uncertainty and berth wait. The authority closes
bidding at 7 s. Vehicle 8's 12 kJ reserve is infeasible. Lower cost wins,
with vehicle ID breaking a tie. Only the current owner can acknowledge
and complete a lease, and completion requires the matching acknowledgment.

| Trial | Accepted vehicle and lease | Observed outcome |
|---|---|---|
| Auction | 1, 1 | Eight bids and one completion |
| Offline | 2, 1 | Vehicle 1 sleeps throughout the trial |
| LateBid | 2, 1 | Vehicle 1 misses the cutoff |
| LostAward | 2, 2 | The first winner discards its award before acting |
| TwoClaims | 1, 1 | Vehicle 2's competing acknowledgment and completion are refused |
| StaleCompletion | 2, 2 | Vehicle 1's old completion arrives after reassignment |

The authority advances the roster version on expiry and chooses the next
bid. Vehicles cannot self-award during isolation. The trial measures
coordination traffic and lease decisions for a single task. Local timers
represent work, with no maneuver or docking claim. Neither these private
research frames nor the four native paths establish external wire
interoperability or a deployment-scale result.
