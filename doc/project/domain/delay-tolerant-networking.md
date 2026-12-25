# Delay-tolerant delivery

A buoy stores a reading for a second before it creates a bundle.
How much of the original lifetime remains? Keep the source,
sequence and sampling time with the record. Trace bundle creation,
storage admission and application delivery separately so that the
waiting time at the buoy appears in the final age.

## Check the time budgets

In `tests/protocol/maritime/MarineDtnGateway.test` a record generated at
1 s is offered at 2.1 s with a deadline of 4.5 s. The remaining observation
budget at the offer is 2.4 s. Restarting its original 3.5 s budget would
incorrectly allow delivery until 5.6 s. Check the destination just before
and exactly at its exclusive observation deadline. Apply the bundle's own
lifetime rules independently.

## Trace retained copies

For each queue and convergence layer, identify the copy owner, expiry
event and release condition. Exercise a contact that closes during a
transfer and an acknowledgement arriving after expiry. Verify which
copies can still transmit bytes. On restart, a late acknowledgement must
not retire an unrelated transfer.

For routing, compare contact eligibility with the independent rows in
`tests/unit/data/bundle-contact-routing.csv`. Check the first selected
contact and start, finish and arrival times. A reachable path can still
miss the observation deadline.
