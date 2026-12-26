# Following a vessel through two VDE-SAT passes

A ship gets a minute with a satellite at 60 s and another minute at 180 s.
Look at the ship’s schedule during the gap. What survives from the first
pass? Track each reading beyond the satellite to find out when it reaches
shore.

In the handover example, watch `VdeSatMac` on the ship. A zero satellite
identifier means the ship has no active schedule. In the delivery example,
also inspect `BundleProtocolAgent` on the ground. A valid satellite schedule
can still leave the reading waiting for its final link.

The first satellite, `sat[0]` with identifier 1, serves the interval [60,
120 s). The second, `sat[1]` with identifier 2, serves [180, 240 s). Follow
the switch in the optional 3D sky view. In the observation experiment,
follow the record through the satellite receiver and the BPv7 ground relay
as well.

[One vessel, two passes, two deliveries](TWO-PASS.md) follows successive
readings from the same source through both satellites and shows how omitting
the second ground contact changes the shore result.

## Watch the handover and check the delivery

Follow the [release build instructions](../../../README.md#build-ardora).
Start in the ARDORA root. Look for the active satellite identifier in
the first run and the observation at shore in the second.

```sh
cd showcases/vdes/constellation
ardora --release -u Cmdenv -c ConstellationHandover -r 0
ardora --release -u Cmdenv -c ConstellationObservation -r 0
```

With OpenSceneGraph enabled in INET, follow the blue pass arcs in Qtenv.

```sh
ardora --release -u Qtenv -c Constellation3d -r 0
```

Both failure controls leave the shore sink's `unique` count at zero.
In `ConstellationObservationMissedContact` the ground contact closes
before the record arrives. In `ConstellationObservationExpired` the
bundle expires before the contact opens. Check the relay to tell
these cases apart.

Run `python3 -m unittest -v test_constellation` in the same directory
to check those controls and the corresponding 3D configurations.
The test also runs a four-satellite schedule with and without ground
contacts. The [orbit generator](ORBIT-GENERATOR.md) explains how to
prepare that schedule and which assumptions affect visibility.

The complementary [contact and backhaul study](NETWORK-STUDY.md) explores
satellite queues, shared beam resources and alternative coastal paths with
an explicitly simplified slot model.
