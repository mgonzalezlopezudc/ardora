# JANUS observations to shore

Follow a single observation across the buoy. Underwater it arrives as a
JANUS transmission. On the way to shore it travels as a UDP payload. The
mapper at the buoy gives the observation an identity you can follow through
the queue.

The `JanusObservation` configuration has one submerged JANUS sensor at a
depth of 150 m, a stationary receiver collocated with the buoy's IP host, and
a shore sink reachable across Ethernet. The buoy maps one validated JANUS
baseline event into a local observation record, submits it to the observation
gateway over UDP loopback, and forwards it to shore from the gateway's FIFO.

The mapper assigns source ID 77 and sequences 0 and 1. The record timestamps
are the JANUS receipt times at the buoy, 3.4 s and 9.4 s. The first observation
waits in the FIFO until the wired service window opens at 4 s. The second can
be submitted immediately. The sink measures observation delay from receipt at
the buoy. The payload is the project-local event byte followed by the eight
baseline bytes.

The `JanusObservation` configuration supplies five repetitions with seeds
0 through 4. After [building ARDORA](../../README.md#build-ardora), run
`ardora --release -u Cmdenv -c JanusObservation -r 0` here for the first. The buoy gateway records ingress, admission, and
local submission. The independent shore sink records unique arrivals and
observation delay.

The [gateway design and verification](../../doc/project/evidence/model/acoustic/janus-gateway-design.md)
define the supported tuple, the timestamp origin, and the boundaries of this
stationary demonstration.
