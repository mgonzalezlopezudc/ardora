# Optical sensor transfer during a survey

At 4 s the logger stops receiving a vehicle's optical reports.
The transmitter still works. Has the vehicle turned, or has its
path taken the logger outside the beam?

`OpticalInterface` sends a narrow beam. `OpticalPathLoss` checks the
transmitter’s direction and the receiver’s field of view. A logger can sit
inside the beam while facing away from it. Check the reception at 4 s against
both angles.

Send the same 16-byte synthetic water-quality observation at 1,
4 and 7 s. Start with fixed alignment, compare fixed misalignment
and then replay the three-dimensional survey. Run from this
directory with the ARDORA environment loaded.

```sh
ardora -u Cmdenv -c Survey omnetpp.ini
```

In the survey the sender starts 10 m from the logger and moves laterally to a 10 m offset at 4 s. The angle to the logger is then 45°, outside the configured 20° cone. The sender returns to its starting position by 6 s. The simulation uses a fixed attitude throughout.

| Configuration | Expected observations at the UDP sink |
|---|---:|
| Aligned | 3 |
| Misaligned | 0 |
| Survey | 2 |

The interface uses the isolated optical power model and a half-duplex MAC without acknowledgements. Wavelength, extinction, refractive index and aperture are synthetic parameters. The example runs without an electrical energy consumer.
