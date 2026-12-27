# Observatory V — when should the fleet respond?

A fresh temperature map can miss an entire hour-long front between
samples. Compare a three-hour periodic network with a rotating set of
sensors. Then ask how often a second nearby reading can rule out a
spurious warning. The [study record](../../audit/ocean/v/README.md)
reports all four policies on matched deployments.

## Reproduce from the repository root

Use a C++17 compiler, Python 3 and the configured ARDORA environment.
The maritime runner records the selected library environment. The
campaign itself compiles standalone C++ programs, independent of the
OMNeT++ event loop. Each output directory must be new.

```bash
source ./setenv
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py observatoryv --mode "$mode" --output "$work/$mode" || exit 1
done
for file in runs.csv timeline.csv checks.txt; do
    cmp "$work"/{release,debug}/observatoryv/"$file"
done
python3 showcases/observatoryv/check.py --mode release --study --jobs 5 --output "$work/full"
python3 showcases/observatoryv/verify.py "$work/full"
for file in runs.csv timeline.csv track.csv; do
    cmp "$work/full/$file" "audit/ocean/v/$file"
done
(cd "$work/full" && sha256sum -c "$OLDPWD/audit/ocean/v/observations.sha256")
python3 showcases/observatoryv/doc/build_explorer.py --input "$work/full" --output "$work/explorer.html"
```

The compact run uses seed 799 over three days. The study uses 800–811
over 180 days. Compare bytes on the reference platform. The manifest
records the compiler and input digests. The control builds keep C++
assertions enabled in both modes. The full scorer requires the generated
receipt file, whose checksum is archived in place of its 47 MB contents.

## From temperature to warning

1. Place an eight-by-eight grid of instruments 32 m apart in each of
   16 sectors, with a 50 m vertical link to the surface. At the start
   of each day draw one sector, a three-by-three patch inside it and
   an onset in slots 6–59. Add 4 °C to a synthetic 14–16 °C signal for
   three 20-minute slots inside that patch. Independently, each site
   has a 0.00015 chance of a 4 °C nuisance spike per slot. The indexed
   draws are common to all four policies.
2. **P0** samples every ninth slot. **P1–P3** sample when the zero-based
   site and slot indices sum to a multiple of five. A reading at or above
   17 °C wakes the same instrument for the next two slots. This is a
   synthetic temperature threshold. Truth labels never select a route,
   issue a warning or dispatch a vehicle.
3. Enqueue each measurement until receipt or expiry at age nine slots.
   Attempt the oldest pending reading first. In **P0–P2** only the home
   collector can take it. **P3** ranks available collectors within 550 m
   by distance plus a penalty up to 100 m proportional to battery depletion.
   It can send a second hot copy to a distinct collector 120 seconds later.
   Reserve 3 mJ per attempt, debit actual modeled cost even on loss and
   merge successful copies into one receipt. A shared backhaul interruption
   blocks slots 900–902 in each 30-day cycle. The sensor retains custody
   until acknowledgement. Backhaul and acknowledgement are ideal otherwise.
4. Apply the [tone profile](CHANNEL.md) to each batch. Use the actual
   position and segment velocity at 0 and 120 s respectively. The 100 s
   access window and guards fit within each 120 s segment. Near-surface
   [fleet motion](FLEET.md) continues for ten segments per slot. Shore
   processes unique receipts in site order at slot close. Latency sums
   acoustic arrival time and queue wait, excluding the wait for scoring.
5. **P0–P1** warn on one recent high. **P2–P3** require two different
   sites within one row and column of each other in the same sector.
   Both samples must be at most 40 minutes old. The first eligible
   neighbour in source order supplies the second witness. Suppress further
   warnings in that sector for two hours. Only P3 sends that demand to
   the next fleet update. Count a hit once per event if a witness sampled
   the affected patch during the event and the warning arrived within
   four hours of onset. Warnings at the final cutoff are excluded.
6. Count all 1,024 sites at every slot close. A site is fresh if shore has
   a measurement no more than 12 slots old. The independent Python scorer
   reconstructs coverage as a union of receipt intervals and repeats
   the warning decisions from the first P3 deployment's receipts.

Each sensor starts with 92–114 J and holds up to 114 J. A sample costs
2 mJ. Supply is 31 µW except on the last three days of every 30-day
cycle, when it falls to 4 µW. Background demand is 24 µW. At slot close
the ledger adds supply, pays background demand and spills excess. These
chosen values keep the instruments powered even with worst-case attempt
reserves. The low-charge control exercises the separate depletion branch.

## Inspect the evidence

Open the [offline explorer](doc/explorer.html) or the [walkthrough](doc/index.rst).
To inspect a recorded slot in Qtenv with Qt 6 development files and
pkg-config installed, run `showcases/observatoryv/doc/replay/open.sh 11`
and repeat with 12. The script builds a temporary module and selects
Fusion style and colors in an isolated profile. Its clock remains at
initialization. Slots 0–143 come from the first two days of the reference
run. The replay shows recorded decisions and positions.

The [independent peer](PEER.md) exercises the contact interface and
separate BELLHOP delay records. The campaign uses synthetic links.
The results cannot establish modem performance, field calibration,
wire-protocol conformance or safe real-world vehicle operation.
