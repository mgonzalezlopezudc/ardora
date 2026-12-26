# Engineering requirements for a model change

![A sample taken at 4 s reaches the gateway at 5.9 s. With a two-second age limit it expires at 6 s.](../../src/chapter-art/photorealistic/when-the-clock-starts.svg)

The gateway receives a reading at 5.9 s. You give it a two-second timer. By
the time the timer fires at 7.9 s, the reading has been too old to use for
almost two seconds.

The sensor took the sample at 4 s, so its two seconds run out at 6 s.
**Specify where the clock starts.** Give the parameter a unit, a time
origin and an event that enforces the limit.

## Define the public contract

Declare physical units, defaults, supported ranges, invalid combinations
and any sentinel values in NED. Use a typed parameter for a quantity.
When a name alone could hide the reference, state it explicitly, for
example depth below the surface or altitude above the ellipsoid. Keep
the configured value separate from a changing estimate.

Name counters after the event and the owner. A request accepted by a
gateway, a completed radio transfer and a unique receipt each need a
distinct observable. Register object types used in signal declarations
and specify whether listeners can retain the value. Run a debug listener
test that triggers each new signal.

## Own every transition

Identify the owner of the queued packet, the timer that may release it
and the callback that completes it. Serialize everything a remote peer
must know. Keep local metadata in tags. Exercise the serialized path with
a peer that cannot inspect the sender's private state.

Schedule using simulation time. Draw from an assigned simulator random
stream and preserve the decision when observers query it repeatedly.
Live inputs belong at a documented boundary with a replay control.
Cancel pending events at shutdown and exercise restart with an outstanding
request. Document the order when events can occur on the same tick.

## Verify the public claim

Keep setup, cache population and state changes outside assertions.
Verify a documented release result with an explicit comparison or a
check of the resulting data. Use assertions for additional invariants.
A printed success message can survive disabled assertions.

For a new parameter, list the default, each behaviorally distinct range,
the exact boundary and the expected rejection. Use the
[gateway matrix](../domain/gateways.md) as a worked example. Test a
contrasting input that should change the verdict and retain its observed
failure with the evidence.

Run `make check-project` to check the repository. With the upstream INET
checkout available, `make check-models` also checks the model definitions. Use
`make check-manual` to check the manual without a display and `make docs` to
build the manual and the API pages.
