# WHOI FSK Rate 0 timing reference

You have a 32-byte packet and an 80 bit/s modem. You book 3.2 s on the
channel. The modem is still sending when the next packet is due.

That calculation covered just the 256 service bits. Check the [WHOI packet
burst
rates](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/)
before setting a timer. The FSK Rate 0 packet takes **3.9 s** and the
signal including cycle initiation (CI) takes **5 s**.

In the [packet experiment](../../showcases/acousticmodems/doc/index.rst),
`FixedModemTimingTx` uses the 3.9 s interval. Check when the last bit reaches
`FixedAcousticModemRadio` before comparing the number of decoded packets.

The offline descriptor uses the packet interval alone, 32 service
bytes and 4 kHz of bandwidth. Check that the selected simulation
clock can represent that interval exactly.

Run the checker from the repository root with the retained manufacturer HTML and the simulation time resolution to be checked.

```sh
python3 examples/acousticmodems/check_modem_profile.py \
    examples/acousticmodems/whoi-fsk-rate0.json \
    --source /path/to/retained/whoi-timing.html \
    --service-bits 256 --time-scale-exponent -9
python3 -m unittest discover -s examples/acousticmodems -p test_modem_profile.py -v
```

The expected result at nanosecond resolution is 3,900,000,000 ticks. The checker requires the exact source digest because the live page may change. The unit tests use a synthetic artifact and exercise the same validation without a network connection. [Qualification record and retained source location](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).

## Timing comparison

| Case | Interval | Basis |
|---|---:|---|
| WHOI FSK Rate 0 service unit | 3.9 s | Manufacturer packet timing for 32 service bytes |
| WHOI signal with CI | 5.0 s | Manufacturer aggregate timing including cycle initiation |
| Generic synthetic control | 1.1 s | 1,000 bits at 1,000 bit/s plus 0.1 s preamble |

The generic control uses its own frame length and rate. The energy fixture uses separate synthetic state powers and checks both idle-power configurations over ten seconds. A calibrated reception comparison depends on matched whole-frame trials and phase timings. [Qualification evidence](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).
