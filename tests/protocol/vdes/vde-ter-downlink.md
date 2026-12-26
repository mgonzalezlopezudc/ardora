# Assigned terrestrial downlink

The shore application requests an addressed unsigned segment through `VdeSocket::sendSegment`. Shore starts the association with Messages 90 and 4 in one ASC burst. The announcement names the endpoints and the grant supplies the Link ID, data and acknowledgment logical channels, and activation frame. A ship requires both messages to open the association. The ship transmits Message 13 on the assigned DSCH.

```mermaid
sequenceDiagram
    participant Shore
    participant Ship
    Shore->>Ship: Messages 90 and 4 on ASC
    Shore->>Ship: Fragments on the assigned DC in frame F
    Shore->>Ship: Message 4 on the last ASC of frame F
    Ship->>Shore: Message 13 on DSCH in frame F
    Shore->>Ship: Retry and further fragments on the renewed DC in F+1
```

In the controlled simplex map, ASC slot 84 precedes DSCH slots 85–89. For an expected continuation, shore transmits the new assignment before it knows the acknowledgment's bitmap. It computes the next fragment positions after the acknowledgment opportunity. If shore expected the segment to end and receives a NACK, the next legal ASC announces a later granted retry frame. The same timing applies when the final acknowledgment is lost. A ship retains its completed reassembly history through this recovery interval so it can acknowledge the repeated fragments with one application delivery.

`M20922VdeTerShoreToShip.test` checks five variants. Loss in an intermediate row exercises the advance ASC renewal and selective DSCH acknowledgment. Final-row fragment loss, final acknowledgment loss, and two lost final acknowledgments exercise delayed retry, duplicate suppression, deadline failure, and fresh access. The fifth variant removes the announcement from the received initial composite and checks that the assignment cannot open a receive association on its own. The second vessel does not deliver addressed traffic in any variant.

## Trace an S-124 warning

A ship can display a warning even when the sender times out. To see the
difference, run [the session test](M20922VdeTerWarningSession.test) from
the repository root after building the matching ARDORA and INET libraries.

```bash
source ./setenv
MODE=release tests/run-test tests/protocol/vdes/M20922VdeTerWarningSession.test
MODE=debug tests/run-test tests/protocol/vdes/M20922VdeTerWarningSession.test
```

The test runs the first 140 s of the [Passage scenario](../../../showcases/maritimeservices/README.md).
At 120 s the western station sends [issue.gml](../../../showcases/maritimeservices/issue.gml).
A probe observes each transmission at the radio medium and checks the same
bytes at the other radio's output. Only then can it discard a selected
packet before the receiving medium access control (MAC) module processes it.
The probe compares delivery at the ship's socket, activation by the warning
application and the result returned to the shore socket.

| Run | Packet discarded | Expected transfer and result |
|---|---|---|
| 0 | None | Ten fragments, one delivery and a positive acknowledgement (ACK). Shore reports success on receiving the ACK. |
| 1 | Tenth fragment | The newest negative acknowledgement (NACK) mask is `0x0200`. Only fragment number 9 returns, as a new start at position 1. The ship activates the warning and sends masks `0x0200, 0, 0` from oldest to newest. Shore reports success. |
| 2 | First ACK | Shore repeats all ten fragments. The ship has already delivered the warning. It sends another ACK without delivering a duplicate. Shore reports success on the second ACK. |
| 3 | Both ACKs | The ship still activates the warning once. Shore reports `VDE_NO_ACK` at 129.601 s, the start of frame 54 plus the model's 1 ms allowance. |

### How the test derives the expected bytes and times

The following references are to [ITU-R M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en).
The probe reads byte offsets directly and computes slot boundaries from
2/75 s per slot, independently of ARDORA's codecs and slot map.

* Annex 4 §4.28.4, Figure 35 and Tables 37 and 39 describe the paired
  announcement and grant. The 24-byte Message 90 carries both original and
  immediate endpoints, priority zero and terminal capabilities 2. Message 4
  assigns logical channels 3 and 4, Link ID 17 and a one-frame delay.
* Annex 4 §4.8 distinguishes announcement (ASC), data (DC) and reply (DSCH)
  slots. In this controlled simplex scenario the western station uses ASC
  slot 54 in frame 50. Data follows in frame 51 at slots 1, 7, …, 55 and
  the reply at slot 85. Frames and slots here count from zero at simulation
  start, with 90 slots per frame. Recovery uses the same assignment slot in
  frame 52 and lane in frame 53. These are scenario choices.
* Annex 4 Table 54 gives the unsigned segment header. Transaction zero and
  a 2,054-byte payload give `00 00 08 06`. Annex 2 Table 8 gives 1,872
  information bits for [Link ID 17](vde-ter-phy-resources.md). This leaves
  215 bytes after the 15-byte fragment header and four CRC bytes.
  The probe compares nine 215-byte ranges and one 123-byte range against
  the header and original file, with Messages 74, 75 and 76 and padding 81
  as applicable (Annex 4 §§4.9.10–13).
* The probe checks the 157.2375 MHz centre frequency, 100 kHz bandwidth
  and duration of 1,984 symbols at 76,800 symbols/s. For each session burst
  the 234-byte block including padding and CRC must give zero remainder
  under Annex 4 §4.10 and Annex 2 §1.2.5. The model's Link ID prefix is
  outside the block.
* Annex 4 Table 38 gives the exact ten-fragment loss example in run 1.
  The three masks refer to consecutive frames. Two frames later the same
  bit has moved to the oldest mask. A check of just the latest mask would
  miss a receiver that cleared the history too soon.

Annex 4 §4.18 describes continuing as if acknowledged after missing a
reply and stopping after three frames without an ACK. Section 4.28.4
retains the allocation pending confirmation or the retry limit. The
specific replay of a final group, retry slot and deadline allowance
exercise ARDORA's policy. The probe checks both MACs' active bulletin
identity and expiry and the ship's simplex permissions. It does not
independently decode bulletin fragments, evaluate channel quality,
simulate fading or follow the later cell crossing and cancellation.

## Follow the cancellation across stations

A ship can hear every fragment of a cancellation and still have no
usable transfer. The [crossing fixture](M20922VdeTerWarningRecovery.test)
uses the same [warning schedules](../../../showcases/maritimeservices/omnetpp.ini)
as the showcase. Run it alongside the
[bulletin and reservation checks](vde-ter-warning-handover.md).

```bash
source ./setenv
MODE=release tests/run-test tests/protocol/vdes/M20922VdeTerWarning{Handover,Recovery}.test
MODE=debug tests/run-test tests/protocol/vdes/M20922VdeTerWarning{Handover,Recovery}.test
```

The main run uses `Replay`. The [checker](check-warning-crossing.py)
also runs `Earlier`, `Passage`, `Recovery`, `AutoRecovery`, `AutoEarlier`
and `AutoNoFile` with the same observer. It compares all non-bulletin
terrestrial bursts at transmission and both receiving radios. An
overheard packet must not cause an extra delivery. Socket submissions,
incoming data, completion results and changes to the ship's warning
register have separate comparisons. The checker uses integer picoseconds
and zero-based frames and slots from simulation start.

| Case | What the radios exchange | What the ship sees |
|---|---|---|
| Earlier and AutoEarlier | West grants in frame 160, slot 54. Twelve fragments follow in frame 161. | The cancellation arrives at 388.213 s, before the controller changes. No query. |
| Passage | The western grant slips to frame 161. Both groups of twelve arrive at the ship's radio in frames 162 and 164, under east's bulletin. | No delivery at the service socket. No reply to west, which times out at 396.001 s. |
| Recovery | The ship submits at 470 s. Message 92 goes to east in frame 198, slot 18. East acknowledges in slot 72 and grants in slot 78. | The cancellation from east arrives at 479.466 s. |
| AutoRecovery | Submission follows the controller change at 388.8 s. The same three messages use frame 164 while west is retrying. | The query succeeds at 395.546 s. The cancellation reaches the socket at 397.866 s. |
| AutoNoFile | East acknowledges the short request but sends no grant or dataset. | The warning stays active through 720 s. |
| Replay | East repeats the cancellation and then sends the old issue, with new transaction numbers. | Both reach the socket. Neither changes the display. |

Each downlink uses the announcement, grant and fragment fields described
above. The 2,383-byte cancellation plus four header bytes requires eleven
215-byte fragments and a final 22 bytes. West assigns logical channels
3 and 4, east 7 and 8. The short query uses Message 92 and a Message 13
reply (M.2092-2 Annex 4 Tables 40 and 38). The checker builds the blocks
from the original files and fixed field expectations, including the
CRC. This is separate from the model serializers.

In `Earlier` the ship transmits its assigned reply at 388.667 s. Its
position is already outside the western area. ARDORA keeps an existing
assignment until the frame boundary at 388.8 s. At that boundary the
new controller invalidates the old receive session. This mid-frame
reply, the timeout allowance, the exercise query and its trigger are
model choices. The two stations do not transfer the session between
them. The test makes no claim about continuous service or automatic
discovery of warnings that the ship has never received.

## Priority under load

The crossing checker also runs `Congested`, `Priority` and their
`Deadline` variants. The eastern station has only lane 3. Its first
announcement in frame 162 grants frame 163. After use, ARDORA holds
the lane through the next three frames for acknowledgement history.
The next announcement can therefore occur in frame 166 for data in
167. The 60 s runs use frames 162, 166, 170 and 174, all at slot 72.
Two grant intervals span eight frames of 2.4 s each.

The shore socket numbers requests on submission. The MAC assigns
transaction sequences in grant order. In `Priority`, request 4 must
therefore carry sequence 1. The checker compares the serialized blocks
and sequence at the ship as well as the request ID completed at shore.
In the 13 s runs it checks the exact expiry time of each unsent request
and rejects any extra burst, delivery or change to the warning register.

[The queue fixture](VdeTerDownlinkPriority.test) introduces two expedited
requests while a grant is outstanding. It checks that this transfer goes
first and each class keeps its submission order. A ship and a shore
broadcast each receive an invalid-data result for the expedited mode.

[ITU-R M.2092-2](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en)
Annex 4 §5 places priority and congestion handling in the link layer.
Section 4.28.4 and Figure 35 describe the addressed downlink. The two
queue classes, reply preference and test deadlines are ARDORA choices.
No priority field is added to Message 90. Neither the bulletin priority
nor the equipment's precedence among AIS, ASM and VDE changes.
