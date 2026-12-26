# How well does P.1812 predict an Irish Sea crossing?

For the fixed Kippure–Dalton link, the predicted median field is within
1 dB of the observation. At 10% of time the model predicts almost 19 dB
more than observed. Each row gives the field strength exceeded for the
indicated fraction of time. For example, the measured field exceeded
21 dBµV/m for 10% of the observation period.

| Time | Measured (dBµV/m) | P.1812-8 (dBµV/m) | Predicted − measured (dB) |
|---:|---:|---:|---:|
| 1% | 39.0 | 49.719 | +10.719 |
| 10% | 21.0 | 39.968 | +18.968 |
| 50% | 19.0 | 18.143 | −0.857 |

These three statistics describe one fixed broadcast path at 95.30 MHz.
They cannot establish performance at 162 MHz, coverage for moving ships
or packet delivery probabilities. The simulation's 10 km transects use
separate synthetic inputs. No parameter was fitted to the observations.

## Reproduce the numbers

Use Python 3, NumPy and a local checkout of
[Py1812 at 6c9061dd022e93c84169059a016643926ce89964](https://github.com/eeveetza/Py1812/tree/6c9061dd022e93c84169059a016643926ce89964).
Follow its digital map instructions to extract `DN50.TXT` and `N050.TXT`
from the [P.1812-8 map package](https://www.itu.int/dms_pubrec/itu-r/rec/p/R-REC-P.1812-8-202509-I!!ZIP-E.zip)
into `src/Py1812/maps`. Save the [ITU-R databank ZIP](https://www.itu.int/dms_pub/itu-r/oth/0a/04/R0A0400005B0001ZIPE.zip)
outside the repository. The checks run offline once the inputs are in place.
From this directory run

```bash
export PYTHONPATH=/path/to/Py1812/src
(cd "$PYTHONPATH/Py1812" && python3 initiate_digital_maps.py)
python3 check_paths.py
python3 check_paths.py --archive /path/to/radio.zip
```

The first check exercises the zone boundary, the actual ridge samples
and both fixed losses in [paths.inc](paths.inc). Run `python3 paths.py` to
regenerate that file. The second check additionally verifies the SHA-256
digests of the archive, model source and terrain file, reads the measured
fields and recomputes the table. The tolerance of 0.0005 dB checks the
printed predictions to three decimal places. It describes numerical
reproducibility only.

## Inputs and geometry

* The [ITU-R Study Group 3 databank](https://www.itu.int/en/ITU-R/study-groups/rsg3/Pages/dtbank-vhf-uhf.aspx)
  gives field strengths normalized to 1 kW effective radiated power.
  Record 200534 in `disk2/bands1_3/BANDII.TIM` covers November 1983 to
  November 1984, all hours, reference BBC91/8. Following the proposed
  time-series layout in [Annex 1, Table VI-1](https://www.itu.int/oth/R0A0400005D/en),
  count the record number as field zero and retain empty fields between
  vertical bars. The 1%, 10% and 50% fields are 42, 45 and 46.
* [check_paths.py](check_paths.py) calls `P1812.bt_loss` separately at each
  percentage with vertical polarization as reported for the transmitter,
  antenna heights of 60 and 7 m above ground, 1 kW, zero additional gains
  and 50% location probability. The receiver polarization field is blank.
  Py1812 interpolates the maps at the path centre.
* The approximate [b2iseac terrain profile](https://github.com/eeveetza/Py1812/blob/6c9061dd022e93c84169059a016643926ce89964/tests/validation_profiles/b2iseac.csv)
  supplies coordinates, 211 distance and elevation samples, clutter heights
  and the sea mask. Reading stops at the last profile sample. The profile
  spans 235.1 km versus 234.3 km in the archive. Endpoint ground heights
  are 754.4 and 111.3 m versus 753 and 122 m. These differences limit
  attribution of the discrepancies to the model.
* Per [P.1812-8 §§3.3–3.4, Table 3](https://www.itu.int/dms_pubrec/itu-r/rec/p/R-REC-P.1812-8-202509-I!!PDF-E.pdf),
  the shorelines lie midway between adjoining sea and land samples.
  Distances to shore are 17.5 and 3.75 km. All land here lies within
  50 km of the sea. Py1812 code 3 applies through 100 m elevation,
  code 4 above 100 m and code 1 over sea. This also places the top
  three samples of the synthetic 150 m ridge inland. Its median loss
  remains 128.465418 dB, so comparing losses alone misses the zone change.
