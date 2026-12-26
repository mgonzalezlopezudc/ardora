# Gateway admission and delivery

![A record with 90 bytes of data and a 23-byte header exceeds the 100 free bytes by 13.](../../src/chapter-art/photorealistic/what-fits-in-the-queue.svg)

The queue has a free slot. It has 100 bytes to spare. The gateway turns
away a 90-byte payload.

Count the bytes that actually go into storage. The version 1 header adds
23. The serialized record needs 113 bytes, so it misses by 13.

Give the queue one owner. Observe rejection, overflow, admission,
expiry, submission and service outcome separately. Use a receiver
at shore to count distinct deliveries.

## Turn parameters into a test matrix

For {ned}`MarineVdeTerGateway`, hold the service closed while filling the FIFO.
Vary one constraint at a time so a different limit cannot hide the result.

| Input | Boundary and expected observation |
|---|---|
| `queueCapacity` | Fill the last slot, then offer a further valid record. Only the latter should overflow. |
| `queueByteCapacity` | Fit the serialized record exactly, then repeat with one byte less capacity and ample slots. Include the header. |
| `maxRecordAge` | With a positive limit, admit just before expiry and reject at equality. Repeat with −1 s to disable expiry. |
| `serviceInterval` | Keep two records eligible and check submission spacing. Include a delayed first completion. |
| `availability` | Check both ends of a service window and inspect unreleased records at the stop time. |

Write down the configuration, input and expected counters. Then change one
value that should change the outcome. For example, reduce the queue’s byte
limit by one byte when the reading just fits. Check that the old prediction
now fails. When reporting coverage, link to the cases you ran.

## Check both ends

Follow source and sequence across re-encoding. For the [shore delivery
experiment](../guide/experiments.md), compare handoffs, confirmations and
unique records. Add the inverse control from
`tests/protocol/maritime/MarineVdeTerGateway.test`, run 6. Suppressing
the acknowledgement can produce repeated copies at shore and a sender
failure while only one observation is counted.
