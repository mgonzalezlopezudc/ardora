# Acoustic observations over VDE-TER

The ship receives an acknowledgement. Has the shore application
seen the reading yet? Trace the path from an underwater sensor
to a buoy 150 m above it. The ship station at the buoy sends
terrestrial VHF Data Exchange (VDE-TER) short data to a base
station 200 m away. A wired UDP hop completes the route to shore.

The radio confirmation returns to the ship independently of the
last UDP datagram. Compare the sink's unique receipts with the
ship's request results.

`MarineVdeTerGateway` on the ship owns the only observation queue. It submits
one request at a time and uses the original sampling time to set the deadline.
The 23-byte observation header leaves 194 bytes of the 217-byte application
budget for the payload.

At the base station `MarineVdeTerReceiver` hands the reading to
`MarineVdeUdpEgress`. Check that handoff before looking for the reading at
`MarineObservationSink`. A failed UDP delivery can leave a perfectly good
radio receipt.

Run the `AcousticToVdeTer` network with the supplied INI. The single-record
configuration produces one submission, one acknowledged completion and one
unique shore record. The example uses simulated radios, static positions and
the configured shore bulletin.
