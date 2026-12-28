# Reserving an acoustic burst with R-MAC

One reservation delivers three UDP datagrams in the `Burst` case. The sender
leaves a 15 ms gap after the first frame so the middle station can listen for
reservation announcements. In `LostData`, an interfering transmission destroys
the second frame. The receiver reports a bitmap of 5 (binary 101), so only
the missing datagram needs another reservation.

[RMacInterface](../../src/ardora/linklayer/oceanmac/RMacInterface.ned) installs
[RMac](../../src/ardora/linklayer/oceanmac/RMac.cc) between INET's interface
queue and its half-duplex GenericRadio. Ordinary UDP applications generate and
consume the traffic. R-MAC itself sends link frames, controls sleep, reception
and transmission, and retains unconfirmed datagrams across attempts.

## Run the checks

From the repository root, choose a fresh output directory for each run.

```sh
source ./setenv
make MODE=release -j5
python3 showcases/rmac/check.py --mode release --output /tmp/ardora-rmac-release
make MODE=debug -j5
python3 showcases/rmac/check.py --mode debug --output /tmp/ardora-rmac-debug
```

Each run leaves a summary in `results.json`, a log per configuration and the
OMNeT++ scalar and vector files. The checker compares MAC transmissions with
radio state vectors, reconstructs arrival intervals from the geometry, checks
the queue and radio modes and matches receiver delivery to sender confirmation.
The log gives times in nanoseconds. The last byte of each MAC address is the
one-based station number, so address 01 belongs to `peer[0]`.

The checker first tests the shortest valid discovery slot for `Burst`.
Allow 200 ms for propagation and four replies of 10 ms plus one 1 ns
simulation tick each. A slot of 240,000,004 ns fits exactly. A slot one
tick shorter must fail at startup. R-MAC now waits for the transmitter
timing before this check and before drawing the discovery and announcement
offsets. Earlier IPv4 runs could use zero for the frame duration at startup.

| Configuration | What to look for | UDP deliveries | DATA transmissions |
| --- | --- | ---: | ---: |
| Burst | One grant, one window skip and bitmap 7 | 3 | 3 |
| QueueSplit | A two-frame cap leaves the third datagram for the next burst | 3 | 3 |
| OffBand | The intended receiver uses another frequency | 0 | 0 |
| NoSchedule | The sender measures delay but loses the receiver's SYN | 0 | 0 |
| LostGrant | An undecodable grant leaves the first reservation empty | 3 | 3 |
| RetryLimit | The same grant loss with retries disabled | 0 | 0 |
| LostData | Bitmaps 5 and 1 confirm two packets and then the missing one | 3 | 4 |
| LostAck | A repeated request retrieves the cached bitmap | 3 | 3 |
| Contention | Two senders recover after their first requests overlap | 4 | 4 |
| Protected | A competing request reaches the receiver one tick after the protected interval | 4 | 4 |

The interference configurations add a fourth station 15 m from the sender.
It emits an unrelated UDP frame on the same acoustic band at a specified
instant. Its high receive threshold makes it a transmit-only interferer.
The loss cases exercise the acoustic channel without suppressing a message in
the protocol. Their timing depends on the configured seed and geometry.

## Follow one reservation

The source is Peng Xie and Jun-Hong Cui,
[R-MAC, An Energy-Efficient MAC Protocol for Underwater Sensor Networks](https://citeseerx.ist.psu.edu/document?doi=ab82713ef9be5cb9cc810ac1248a65e2eef00d7d&repid=rep1&type=pdf),
UConn technical report UbiNet-TR06-06, June 2007. Section numbers below refer
to that report. The timing values are choices for this demonstration.

1. **Measure the path (§2.2).** All stations listen through setup. Each
   broadcasts ND. Its neighbors return ACK-ND carrying the interval between
   finishing reception and starting the reply. Subtract this turnaround from
   the measured round trip and divide by two. The result includes a control
   frame's airtime. For the 150 m path at 1,500 m/s the result is 110 ms.
   Subtracting the 10 ms control airtime gives the 100 ms propagation delay
   used to map first-bit arrivals.
2. **Learn when to listen (§§2.3–2.4).** SYN advertises the interval until
   the station's first listen window. A receiver subtracts the measured
   latency from the SYN reception time and adds that interval. Each station
   listens for 150 ms every second. The first 10 ms, called the R-window,
   are reserved for ACK-REV. A busy R-window without a decoded grant causes
   two periods of transmission deferral.
3. **Request a burst (§2.5).** The sender takes consecutive IPv4 packets
   addressed to the same neighbor. It maps neighboring R-windows back to
   its own transmit timeline and picks a random admissible control slot.
   REV carries the burst identifier, offset and duration, including gaps
   needed to avoid R-windows.
4. **Notify neighbors before granting access (§§2.6.1–2.6.2, 2.7.1).**
   The receiver collects requests across two listen windows and randomly
   selects one sender. It schedules ACK-REV in each other neighbor's mapped
   R-window, allowing a round trip before the sender's grant. Each notice
   carries the time remaining to the same reserved arrival interval.
   A neighbor subtracts its path delay to determine when it must stay silent.
5. **Confirm delivery (§§2.6.3, 2.7.2).** The sender transmits only after
   receiving the matching grant. The receiver accepts frames from the
   selected source, burst and attempt inside its reserved interval, then
   schedules ACK-DATA in the sender's listen window. Bit zero confirms the
   first frame. A partial bitmap leaves only missing packets for a new burst.
   After an ACK timeout the sender repeats REV with the same burst ID. The
   receiver can answer with its last bitmap without granting another burst.

For example, `Burst` places the observer at 75 m, midway along the path.
The receiver sends its notice at 8.195 s and its grant at 8.900 s. Both
specify a reserved arrival interval starting at 9.250 s. The first DATA
leaves at 9.150 s. A second departure at 9.190 s would reach the observer
at 9.240 s and overlap its 9.245–9.255 s R-window. The sender waits until
9.205 s so the second arrival starts at the end of that window.

## Scope of the implementation

- This stationary profile uses one setup exchange with distinct configured
  slots and listen phases. ND and SYN have random offsets within their slots.
  Replies follow address order. The paper permits random schedule selection,
  additional setup rounds and reselection to resolve overlapping R-windows.
  Here the user must choose compatible phases. Conflicting notice schedules
  leave the sender to retry. Unknown destinations fail at queue service.
- Peers share simulation clock rate, framing and cycle lengths. They exchange
  relative times in simulation ticks. There is no clock drift, mobility
  compensation, periodic update (§2.7.3) or late-join procedure. The one-tick
  wake lead and spacing between consecutive receptions prevent INET from
  processing the next arrival before the previous reception closes.
- The private frame format uses INET PHY protocol 1017, a 54-byte control
  frame including CRC, 32-bit burst and attempt identifiers, and a 32-bit
  bitmap. DATA carries an IPv4 packet padded to the configured MTU. The
  96-bit PHY header, zero preamble, 198-byte MTU and 52,800 bit/s rate yield
  10 ms controls and 40 ms DATA. Use GlobalArp and unicast IPv4 traffic.
- The sender requests once per eligible listen-window close. It waits six
  periods for a grant and four periods after the reserved interval for
  ACK-DATA, then backs off one or two periods. The retry cap applies to
  missing responses within a burst. Partial acknowledgment starts a new
  burst. The receiver waits until the end of an empty reservation.
- These are short, fixed-seed protocol checks. They do not establish energy
  savings, long-term fairness, collision freedom or modem interoperability.
