# Terrestrial VDES verification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** —

The adaptation run delivered 31,000 bytes. The controlled run delivered
15,400. Before attributing the difference to the radio format, check how
many bytes the applications offered. These runs differ in workload.

The terrestrial examples run for 190 seconds in OMNeT++ 6.5.0 with seed set 1. Measure both delays from application submission. Stop the access clock at the first data burst and the delivery clock at the receive indication. Divide the number of application bits delivered by 190 seconds to get goodput.

Count each transmission of Message 4 as a grant, including renewals. A retry repeats a data fragment with the same ordinal for the same request. For TER airtime, add the transmission durations on both physical legs, including bulletins and signalling.

| Configuration | Access delay by request (s) | Delivery delay by request (s) | Delivered bytes | Goodput (bit/s) | Grants | Repeated RF fragments | TER airtime (s) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Controlled | 3.907, 2.027 | 11.773, 7.813 | 15,400 | 648.4 | 7 | 0 | 2.609 |
| Autonomous | 5.853, 0.053 | 9.719, 0.079 | 5,014 | 211.1 | 2 | 0 | 0.775 |
| Coverage transition | 6.307, 4.907 | interrupted, 5.893 | 1,400 | 58.9 | 10 | 0 | 2.893 |
| Rate adaptation | 3.907, 2.027 | 10.013, 9.733 | 31,000 | 1,305.3 | 7 | 0 | 2.351 |

The controlled and adaptation runs exercise different offered payload sizes. The adaptation trace carries 25 data fragments on Link ID 17 and 38 on Link ID 19. These counts establish actual RF use of both modes under functional receiver assumptions.

The coverage run interrupts the initial 60,000-byte request at bulletin expiry at 60 seconds. A new peer request submitted at 72 seconds delivers 1,400 bytes using autonomous resources.

The controlled run and a matched run with terrestrial application sends disabled each emit 69 AIS bursts and one ASM burst. AIS airtime differs by about 0.104 ms, the duration of one nominal AIS bit. The matched run retains sixteen bulletin bursts. These observations describe the selected seed and workload.

## Reproducing the examples

These commands use the original INET fork. For standalone ARDORA, follow the
[VDES examples](../../../../../examples/vdes/README.md).

```sh
cd examples/vdes
inet --debug -u Cmdenv -f omnetpp.ini -c VdeTerControlled -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c VdeTerAutonomous -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c VdeTerCoverageTransition -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c VdeTerRateAdaptation -r 0
inet --debug -u Cmdenv -f omnetpp.ini -c VdeTerControlled -r 0 \
  '--*.shore.terApp.sendTime=-1s' '--*.ship[0].terApp.sendTime=-1s'
```

The run logs contain application submission, delivery and completion, fragment ordinals and Link IDs, and radio transmission start and end times. The independent loss fixtures exercise actual retries and grant expiry. Several narrower earlier fixture variants remain listed in the [session evidence](../../../../../tests/protocol/vdes/vde-ter-sessions.md).

## Builds and protocol regressions

| OMNeT++ 6.5.0 build | Features | Protocol test files passed | Test time |
|---|---|---:|---:|
| Debug | AIS and VDES enabled | 123 of 123 | 88.228 s |
| Release | AIS and VDES enabled | 123 of 123 | 76.625 s |
| Debug in an isolated checkout | AIS enabled, VDES model, examples and tests disabled | 57 of 57 | 77.342 s |

Each count is a protocol test file. Files can run multiple configurations. The disabled build used the same terrestrial implementation revision and confirmed that disabling VDES excludes its model packages while retaining the AIS features. The two enabled runs used `opp_run_protocol_tests --load . -p inet --no-build -w '^tests/protocol/(vdes|ais)$'` with `-m debug` and `-m release` respectively.
