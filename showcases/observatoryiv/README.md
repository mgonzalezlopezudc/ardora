# Observatory IV — 90 days of autonomous collection

Use this experiment to ask whether a seabed network can keep reporting
after its initial energy would have run out. The [native window](../nativeobservatory/README.md)
measures packet delivery for 91 seconds. The endurance simulation replays
the resulting contact opportunities under the [traffic plan](TRAFFIC.md).
The [result record](../../audit/ocean/iv/README.md) separates the two claims.

## Reproduce

From the repository root, build ARDORA and INET in the matching mode.
Use Linux, GNU time, Python 3.14 and a C++17 compiler. All destinations
must be new. The short checks exercise eight native configurations,
traffic and energy controls, [calibration](CALIBRATION.md), and three
policies over three days.

```bash
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py observatoryiv --mode "$mode" --output "$work/$mode" || exit 1
done
cmp "$work"/{release,debug}/nativeobservatory/sites.csv
cmp "$work"/{release,debug}/observatoryiv/runs.csv
python3 showcases/observatoryiv/check.py --mode release --study \
    --sites "$work/release/nativeobservatory/sites.csv" --output "$work/months"
python3 showcases/observatoryiv/verify.py "$work/months"
cmp "$work/months/runs.csv" audit/ocean/iv/runs.csv
cmp "$work/months/inference.json" audit/ocean/iv/inference.json
(cd "$work/months" && sha256sum -c "$OLDPWD/audit/ocean/iv/reference.sha256")
```

For offline replay substitute `audit/ocean/iv/window/sites.csv`. The
checker verifies it against the adjacent Fleet.log. For the other contact
traces use `python3 showcases/nativeobservatory/check.py --verify audit/ocean/iv/window`.
The archived hashes describe the source files, inputs and reference build.
Floating point output may differ on other platforms. Reconciliation permits
absolute error 1e-6 or relative error 1e-10. The byte comparisons above
are a stronger check for the reference platform.

## One wave

1. Every 10,800 s publish relay reserves. Before launch require 12 kJ
   after a conservative 1,200 s propulsion allowance at 40 W, the whole
   wave's 0.6 W hotel load and 100 J for radio use. The planner verifies
   the motion bound and the controller checks the actual return reserve.
   The 0.08 m/s current rotates by 0.31 radians per wave. Repeat that
   forcing every 240 waves. At wave 81 of each cycle, vehicle seed modulo
   eight receives a midcourse alarm. The vehicles use a 600 s dwell and
   reserve 610 s for charging. Unlaunched vehicles remain on deck.
2. Each powered, awake site at the start of the wave measures temperature
   for 4.8 mJ. The one-hour warm event starts at a seed-dependent second
   from 7,200 to 71,999 each day. The detector sees the high/low reading
   only upon delivery. There is one opportunity per wave. A missed report
   is superseded at the next wave. Debit 25 mJ for the attempted report.
   These scenario costs are independent of measured UWAN airtime.
3. Match each global source to its native sector, AUV and gateway. A
   failed contact would block that source. Superimpose 3% erasures keyed
   by seed, source and wave. Debit 10 mJ per vehicle reception. A relay
   consumes 12 or 14 mJ per record. Each of the two relays in a sector
   starts with 400 J and has a 2 µW background load. A deployment-wide
   interruption can block all otherwise eligible transfers in wave 362.
   Replaying the same contact cannot estimate changes in contention.
4. Schedule a successful receipt at vehicle return plus the native
   offer-to-shore interval, about 30.5 s. This conservative service
   allowance is additional to the 600 s survey dwell. The native
   geometry is stationary and local to each acoustic domain. The 90-day
   model moves vehicles across the E4CO chart. It does not recompute the
   radio links as they move.
5. Every 1,200 s starting at 600 s, count all 512 cells. Use only a
   receipt at or before the score time and an acquisition at most four
   hours old. New high readings trigger one warning with a two-hour
   refractory period. Match at most one warning in the four hours after
   onset. A three-hour sampling period can miss the whole event.
6. Accrue the interval's background demand and generation together.
   Usable capacity decreases by 0.1% of initial storage per day. Energy
   above that capacity spills. Source state persists across days 30
   and 60. At day 90 count a site offline if it cannot afford its next
   measurement. Sleeping with sufficient storage counts as available.

## Policy differences

Each site starts with 92–114 J. At 36 µW, 90 days of idle demand alone
would require 279.936 J. The **passive** case has no generation.
**Harvest** supplies 31 µW after conversion except on days 18–20 of each
zero-based 30-day cycle, when the input falls to 4 µW. Both cases use
only the primary relay and keep charging throughout the berth reservation.

**Managed** keeps the same harvesting schedule. Below 45% of current
capacity, an instrument draws 14 µW in the background and skips alternate
waves according to its within-sector index. Each AUV selects the relay
with most projected remaining reports, using the last energy advertisement
and the known report cost. An advertisement expires after one wave. The
controller predicts time to 93% storage using the two charging rates and
disconnects early, preserving the original reservation. Charger input is
195.8 W, halved above 80% charge, with 86.5% conversion efficiency.
The policy comparison combines these changes, including access to the
secondary battery. It cannot isolate the effect of relay ranking alone.

## Independent checks

The reference trace for the managed policy on seed 700 stores initial
energy (I), episode onset (A), source offers, arrivals and cumulative
ledgers (S), and vehicle transactions (V). The Python scorer rebuilds the
freshness grid and warning matches, checks every ledger boundary and
validates complete paired inventories. The runner rejects deliberate
changes in energy, tasks, receipts, clearance and interruption outcomes.
The independent calibration and contact tests cover invalid inventory
membership, wire data, range failures and loss masks.
