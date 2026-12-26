# Derive tests from a claim

![The follow-up leaves at 11.2 s in both cases. The peer must read 42 for the repeat and 20 for the emergency.](../../src/chapter-art/photorealistic/same-time-different-data.svg)

At 11.2 s an underwater transmitter sends its second JANUS packet, exactly
when it promised to repeat a measurement. In one run the receiving device
reads 42. In the other it reads 20. Both departures are on time.

**Make the test tell the packets apart.** The value 42 identifies the
repeated measurement in this fixture. The emergency carries 20.

Derive the expected observation from the standard, a parameter
contract or an independent calculation before inspecting the code
under test. Reusing the implementation formula can reproduce its
error in both places.

## From a standard to a peer observation

1. Record the edition and applicable profile in `evidence/standard` under
   `doc/project`. Identify the clause, preconditions, permitted alternatives
   and behavior outside the profile.
2. In `evidence/protocol` describe the stimulus and observable result in
   words. Separate peer-visible requirements from local scheduling choices.
3. Exercise the real protocol with a controlled peer or input. Include a
   negative case that would expose unconditional acceptance.
4. In `evidence/model` link the result, fixture, configuration, limitations
   and unresolved clauses. Label an unexecuted check as proposed.

For JANUS, the interval table gives a meaning to a decoded repeat index.
The sender’s appointment and cancellation policy belong to the simulator.
In the fixed-background example, repeat index 2 means 9 s. The announcement
starts at 2.2 s, so the eligible follow-up starts at 11.2 s. The peer 150 m away sees the
follow-up from 11.3 to 12.4 s. Checking only the peer’s reservation would
miss a sender that never transmitted. These times apply to this setup
and its chosen index.

Compare two runs that both transmit at 2.2 s and 11.2 s. The probe decodes
the second packet and checks the sender’s `singleRepeatOutcome` signal.

| Run | Head of queue at 11.2 s | Application data | Outcome at 11.2 s |
|---|---|---:|---|
| 1 | Scheduled follow-up | 42 | `REPEAT_SENT` |
| 6 | Emergency | 20 | `REPEAT_EMERGENCY` |

The data values identify these fixture packets. The emergency cancels
the appointment and uses the same slot. A check of departure times alone
would accept the wrong packet. Run the fixture with matching libraries for each mode.

```bash
MODE=release tests/run-test tests/protocol/janus/JanusScheduledService.test
MODE=debug tests/run-test tests/protocol/janus/JanusScheduledService.test
```

The fixture checks the decoded packet, outcome and peer arrival times
in both modes.

## From a parameter to a boundary case

Group settings by observable behavior. For a switch, compare both paths
with an input that makes their outputs differ. For a numeric interval,
exercise each endpoint, an interior point and a value just outside.
Include the default and test interactions that alter the meaning of a
setting.

The imported spectrum fixture checks received power, mean and minimum
signal-to-noise-and-interference ratio, and packet delivery. Its final
case requests a band ending at 13,601 Hz from data ending at 13,600 Hz.

```bash
tests/run-test tests/module/ImportedAcousticSpectrum_1.test
```

The fixture passes when four runs succeed and the fifth fails for the
specified band violation. An unrelated error cannot serve as that control.
Use `tests/module/ImportedAcousticOverlap_1.test` to exercise both values
of `attenuateWithCenterFrequency` with overlapping receptions.

## Choose the smallest sufficient test

Choose the simplest test that would fail if your claim were wrong.

| Test layer | Scope | Use it when… |
|---|---|---|
| **Unit test** | Isolated conversion, clock, or equation | Verifying framing math, unit scaling, or boundary ticks |
| **Module fixture** | One radio, channel, or mobility model | Verifying SNIR, overlap, sensitivity cutoff, or track playback |
| **Protocol fixture** | Peer-to-peer message exchange | Verifying timing, reservations, state transitions, and rejections |
| **Scenario comparison** | Multi-owner end-to-end network | Verifying claims spanning gateways, routing, energy, or missions |

Keep the failing input whenever a test exposes a discrepancy, and resolve
whether the model, documented contract, or expectation is wrong before
updating any reference result.
