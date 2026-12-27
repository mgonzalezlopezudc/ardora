# SPDX-License-Identifier: LGPL-3.0-or-later
"""Minute-resolution synthetic controls for sensing and hierarchical fusion."""
import csv
from dataclasses import dataclass, field
import math
from pathlib import Path
import random
import sys

# Temperature °C, salinity g/kg, dissolved oxygen mg/L, turbidity NTU,
# pH, conductivity mS/cm. Noise scales are scenario assumptions.
BASE = (14, 35, 8, 1, 8.1, 48)
SIGMA = (.12, .08, .10, .06, .015, .18)
SIGNAL = (1.8, -.65, -.8, .55, -.12, -.95)
STATES = ("dormant", "normal", "suspicious", "confirming", "active", "recovery")


def adjacent(i, j):
    return i != j and abs(i%8-j%8) <= 1 and abs(i//8-j//8) <= 1


def field_at(t, i):
    # Two simultaneous fronts moving in opposite directions and one short pulse.
    x, y = i%8, i//8
    if 480 <= t < 540:
        phase = (t-480)//20
        if 1 <= y <= 2 and 1+phase <= x <= 3+phase:
            return 1
        if 5 <= y <= 6 and 4-phase <= x <= 6-phase:
            return 2
    if 1080 <= t < 1090 and 2 <= y <= 4 and 3 <= x <= 4:
        return 3
    return 0


def scene(seed):
    rng = random.Random(seed)
    for t in range(1440):
        frame = []
        for i in range(64):
            shift = float(bool(field_at(t, i)))
            # Shared warming affects temperature only, including adjacent instruments.
            nuisance = 1.65 if 800 <= t < 840 else 0
            values = [b+d*shift+rng.gauss(0, sd) for b, d, sd in zip(BASE, SIGNAL, SIGMA)]
            values[0] += .2*math.sin(2*math.pi*t/1440)+nuisance
            frame.append(values)
        yield t, frame


@dataclass
class Sensor:
    state: str = "normal"
    baseline: list = field(default_factory=lambda: list(BASE))
    due: int = 0
    until: int = 0
    last: float = 14
    energy: float = 1.0
    samples: int = 0
    requests: int = 0

    def spend(self, amount):
        if self.energy < amount:
            return False
        self.energy -= amount
        return True

    def step(self, t, values, period, cooperate, fused, requested):
        trigger = False
        if self.state in ("normal", "dormant") and t%20 == 0 and self.spend(.00004):
            trigger = values[0]-self.baseline[0] >= 1 or values[0]-self.last >= 1
            self.last = values[0]
        if (trigger or requested) and self.state in ("normal", "dormant", "recovery"):
            self.state, self.due = "suspicious", min(self.due, t+period)
        wake = cooperate and trigger and self.spend(.00025)
        self.requests += wake
        if t < self.due:
            return wake, None
        if not self.spend(.00215):
            self.state, self.due = "dormant", t+720
            return wake, None
        self.samples += 1
        # The confidence index is a fraction of channels with expected-sign
        # deviations over four synthetic noise standard deviations.
        z = [(x-b)*math.copysign(1, direction)/sigma for x, b, direction, sigma
             in zip(values, self.baseline, SIGNAL, SIGMA)]
        support = sum(v >= 4 for v in z)/len(z)
        high = support >= .5 if fused else z[0] >= 8
        if high:
            self.state = "active" if self.state in ("active", "confirming") else "confirming"
            self.due, self.until = t+(1 if self.state == "active" else period), t+5
        elif self.state in ("active", "confirming") and t < self.until:
            self.due = t+1
        elif self.state in ("active", "confirming", "suspicious"):
            self.state, self.due = "recovery", t+20
        else:
            self.state = "dormant" if self.energy < .2 else "normal"
            self.due = t+(240 if self.state == "dormant" else 120)
            for k, x in enumerate(values):
                self.baseline[k] += .1*max(-SIGMA[k], min(SIGMA[k], x-self.baseline[k]))
        return wake, (support if high else None)


def run(seed, period, cooperate, fused):
    sites = [Sensor(due=i%120) for i in range(64)]
    requests = set()
    reports, warnings = [], []
    suppressed = received = 0
    last = [-100]*64
    last_alarm = [-100]*64
    for t, frame in scene(seed):
        next_requests = set()
        for i, site in enumerate(sites):
            request = i in requests and site.spend(.00005)
            received += request
            wake, confidence = site.step(t, frame[i], period, cooperate, fused, request)
            if wake:
                for j in range(64):
                    if adjacent(i,j):
                        suppressed += j in next_requests
                        next_requests.add(j)
            if confidence is not None and site.spend(.001):
                reports.append((t,i,confidence))
                last[i] = t
                # A collector needs two recently reporting adjacent sites.
                neighbor = next((j for j in range(64) if adjacent(i,j) and t-last[j] <= 5), None)
                if neighbor is None:
                    continue
                # Shore suppresses repeated warnings within a local region.
                region = [j for j in range(64) if abs(j//8-i//8)<=2 and abs(j%8-i%8)<=2]
                if max(last_alarm[j] for j in region) <= t-60:
                    warnings.append((t,i,neighbor,last[neighbor]))
                    last_alarm[i] = t
        requests = next_requests
    # Truth is read here only after all warning decisions are final.
    hits = set()
    repeats = unsupported = 0
    for t,i,n,v in warnings:
        matched = {field_at(t,i), field_at(v,n)} - {0}
        if not matched:
            unsupported += 1
        elif matched <= hits:
            repeats += 1
        else:
            hits.add(min(matched - hits))
    return dict(seed=seed, period=period, cooperative=int(cooperate), fusion=int(fused),
                samples=sum(s.samples for s in sites), requests=sum(s.requests for s in sites),
                received=received, suppressed=suppressed, repeats=repeats, unsupported=unsupported,
                reports=len(reports), warnings=len(warnings), detected=len(hits),
                unmatched=len(warnings)-len(hits), joules=round(sum(1-s.energy for s in sites), 6))


def controls():
    empty = Sensor(energy=0)
    if empty.step(0, BASE, 5, True, True, False) != (False, None) or empty.samples:
        raise ValueError("unpowered measurement")
    due = Sensor(due=1)
    due.step(0, BASE, 5, True, True, True)
    if due.due != 1:
        raise ValueError("wake postponed a scheduled sample")
    s = Sensor(due=120)
    patch = [x+d for x,d in zip(BASE, SIGNAL)]
    if s.step(0, patch, 5, True, True, False) != (True, None) or s.due != 5:
        raise ValueError("request timing")
    for minute, state in ((5,"confirming"), (10,"active"), (15,"recovery"), (35,"normal")):
        s.step(minute, patch if minute<15 else BASE, 5, True, True, False)
        if s.state != state:
            raise ValueError((minute,s.state))
    if adjacent(7,8) or not adjacent(0,9):
        raise ValueError("row boundary")


if __name__ == "__main__":
    controls()
    rows = [run(seed, period, coop, fused) for seed in range(10, 14)
            for period in (20, 5) for coop in (False, True) for fused in (False, True)]
    with Path(sys.argv[1]).open("x") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
