# Delay-tolerant delivery

![The observation clock keeps running. The 1 s sample has just 2.4 s left when offered at 2.1 s for delivery before 4.5 s.](../../src/chapter-art/photorealistic/the-remaining-lifetime.svg)

At 2.1 s the buoy is ready to turn a sensor reading into a **bundle**, a
message it can store until a link opens. The reading has a 3.5 s lifetime.
Give the new bundle all 3.5 s and you’ve just extended the deadline by 1.1
s.

The sensor started the clock at 1 s. The buoy inherited it.

Keep the source, sequence number and sampling time with the reading. Record
when the buoy creates the bundle, when the store accepts it and when the
destination application gets the reading. These times show how much of the
original budget each step used.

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
