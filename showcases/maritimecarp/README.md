# Can an acoustic relay learn from a lost acknowledgement?

The first record disappears on the way from relay A to the buoy.
The source has already received an acknowledgement from A. How can it
learn that B might be a better relay?

Run the comparison from the ARDORA root after building the release library.

```bash
source ./setenv
python3 tests/maritime/acoustic_services.py --suite carp
```

The checker prints the output directory. To watch just the second-hop
failure in Qtenv, use the same shell.

```bash
ardora --release -u Qtenv -f showcases/maritimecarp/omnetpp.ini -c DownstreamPulse -r 0
```

## Follow one observation

The [existing two-relay network](../underwaterrouting/UnderwaterRoutingComparison.ned)
places a sensor at 200 m depth, two relays at 100 and 130 m and a buoy
at 20 m. Four five-byte observations leave the source application at 1,
6, 11 and 16 s. Each expires after 5 s. A receiver threshold excludes
the direct source-to-buoy hop.

1. At 1 s the source broadcasts PING. Both closer relays answer with
   PONG, carrying their rank and their best downstream quality.
2. At 1.6 s the source picks A by address after a tie. Only A receives
   the addressed DATA at its application. A sends an ACK and leaves
   100 ms for transmission before soliciting the sink.
3. In `DownstreamPulse` noise from 2.45 to 2.56 s masks the DATA at
   the sink. A receives no ACK and lowers its downstream quality from
   1 to 0.5. The source still estimates its own link to A at 1.
4. For the second sample, A advertises the reduced quality. The source
   selects B. Inspect `selectedPeer` at the source, `ackTimeouts` at A
   and `deliveredSequence` at the sink. The missing record is sequence 1.

`CarpPulse` instead interrupts the first hop from 1.64 to 1.78 s. The
source changes its own estimate of A. Both interruptions yield choices
A, B, B, B. The station recording the timeout distinguishes the causes.
`TwoPulses` adds a second first-hop interruption at 11.64 s, producing
A, B, B, A. `NoBid` closes the selection window at 10 ms, before a
reply can arrive. `Expiry` ends the lifetime at the selection instant.

## Separate rank from link quality

In `UnequalRanks`, the source has rank 3, A advertises 2 and B advertises
1. The source chooses B four times despite A's lower address. These
ranks are experimental inputs. Both relays can still reach the buoy.

`SlowLearning` and `FastLearning` use the same ranks and noise pulse.
The source receives no ACK for the first transfer to B. The next score
for B is `1 − alpha`, while A retains its initial score of 1/2.
With `alpha = 0.25`, B scores 0.75 and keeps all four transfers.
With `alpha = 0.75`, B scores 0.25 and the source switches to A for
all three remaining transfers. Both runs deliver sequences 2, 3 and 4.

## Compare the cost

| Run 0, seed 0 | Unique arrivals | Summed modem airtime | Four modems over 21 s | Energy per arrival |
| --- | ---: | ---: | ---: | ---: |
| Carp | 4 | 1.537 s | 10.176 J | 2.544 J |
| Dbr | 4 | 0.400 s | 8.860 J | 2.215 J |
| Flooding | 4 | 0.600 s | 9.100 J | 2.275 J |
| CarpPulse | 3 | 1.324 s | 9.929 J | 3.310 J |
| DbrPulse | 4 | 0.400 s | 8.860 J | 2.215 J |
| FloodingPulse | 4 | 0.600 s | 9.100 J | 2.275 J |

The clean CARP run spends 1.183 s sending control packets. The
depth-based routing (DBR) and flooding controls use the same physical
noise windows and offered workload. Their transmissions occur at
different instants. This pulse deliberately targets CARP's DATA timing,
so the difference cannot establish a general protocol ranking.

The checker integrates each modem's transmit state and electrical power
up to the same 21 s endpoint, including idle time. It uses synthetic
powers of 1 W while transmitting, 0.2 W while receiving and 0.1 W while
idle or detecting a busy channel. The last two listening states use equal
power because the radio may retain a busy indication until the next
signal event after a scheduled noise change. The inherited constant
noise setting produces an unused-entry warning when this experiment
selects scheduled acoustic noise.

## Scope of the model

[UnderwaterCarp](../../src/ardora/applications/underwaterrouting/UnderwaterCarp.cc)
implements a research subset of [Basagni et al., section III](https://ece.northeastern.edu/fac-ece/basagni/papers/BasagniPPS12a.pdf).
It estimates each link from DATA/ACK success with a moving average
starting at 1 and weighting the latest outcome by 0.5 by default. Each peer sends
its best downstream estimate quantized to eight bits. Multiply the
local and advertised estimates and divide by the responder's hop count.
A directly reachable sink wins. Equal scores use the lower IPv4 address.

This experiment starts with configured hop counts, one source, a single
outstanding train of one record per node, a 600 ms reply window and
fixed 50 and 250 ms reply offsets. The source drops a new record while
busy. Ranks strictly decrease, and a node acknowledges a repeated record
without forwarding it again. The profile assumes ordered arrivals within
the single source flow. It omits HELLO discovery, adaptive reply windows,
multi-packet trains, power control and retransmission of lost records.
It uses ARDORA-specific UDP datagrams with a 16-byte header. The
application protocol has no dependency on MIoT.
