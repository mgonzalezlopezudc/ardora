# Time-varying acoustic background

Two distinct times in a schedule can land on the same picosecond. The
receiver must reject that schedule at initialization. Move the second event
one tick later and it must accept the pair.

The fixture checks six malformed schedules and a valid one-tick separation.
For the power check, listen from 0 to 10 s. Compare the fixed analytical
spectrum with one scaled by a factor of one from 0 s, four from 2 s and one
half from 5 s. Check point samples and the minimum and maximum integrated
power across both transitions.

The multiplier describes receiver-referred power. Its units and source are
scenario inputs. It does not derive noise from environmental observations
or model spatial variation.
