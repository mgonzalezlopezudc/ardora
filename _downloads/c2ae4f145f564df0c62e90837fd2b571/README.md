# Optical and acoustic sensor transfer on the same survey

Place the surveyor close enough for an optical transmission, then turn it
away from the receiver. The range hardly changes. The fraction of light that
enters the aperture can change sharply. Use the same positions and sampling
times to compare the optical and acoustic paths.

`OpticalInterface` and `AcousticInterface` follow the same motion in
`OpticalAcousticSurvey`. Compare receipt at the logger at 1, 4 and 7 s. A
packet sent during the turn tests alignment as well as distance.

The [hybrid survey](HYBRID.md) adds two-way optical probes, acoustic
fallback and independent steering of the beam and receiver aperture.
The [reservation comparison](HYBRID.md#reserving-the-acoustic-channel)
shows the timing cost of requesting acoustic airtime after an optical timeout.
The [dynamic tracking comparison](DYNAMIC-TRACKING.md) adds sampled
antenna pointing, finite steering speed, heading bias and actuator energy.
The [three-bearer survey](THREE-BEARER.md) probes magnetic induction
after an optical timeout, then uses acoustic when both replies are missing.

The survey vehicle and logger each have an optical and an acoustic interface. The two configurations use the same positions, mobile track and three 16-byte offers at 1, 4 and 7 s. Static routes select a different subnet in each run. Each source sends every record over its selected bearer.

Run from this directory.

```sh
ardora -u Cmdenv -c OpticalBearer omnetpp.ini
ardora -u Cmdenv -c AcousticBearer omnetpp.ini
python3 analyze_survey.py --bearer optical 'results/OpticalBearer-#0.vec'
python3 analyze_survey.py --bearer acoustic 'results/AcousticBearer-#0.vec'
python3 -m unittest -v
```

The analyzer checks that each offer crosses the selected MAC and that the other MAC sends no packet. It joins the logger's first receipt of each sequence to its generated payload size and timestamp. The analysis horizon is [0,8) s. Both runs use the same scheduled contact windows [0,2.5) and [5.5,8) s, covering 62.5% of the horizon. The windows are declared independently of packet delivery.

| Bearer | Offered / delivered | Survey goodput | Contact goodput | Mean delay |
|---|---:|---:|---:|---:|
| Optical | 3 / 2 | 4 B/s | 6.4 B/s | 0.632044 ms |
| Acoustic | 3 / 3 | 6 B/s | 6.4 B/s | 170.787141 ms |

At 4 s the source is laterally offset by 10 m. Its optical beam misses the logger at that position. The acoustic link still delivers the record at 4.172628090 s, outside the declared contact windows. That receipt contributes to survey goodput. Delay includes the configured transmission durations and propagation.

The standalone build includes both interfaces. Keep the IPv4, UDP,
queueing and mobility support in INET. The route selects the interface
for each run. To measure electrical energy, add a consumer to each
modem. This comparison instantiates neither consumer.
