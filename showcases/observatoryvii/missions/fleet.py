#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Deterministic, minute-step fleet decision experiment; distances in km."""
from dataclasses import dataclass
from math import hypot

HORIZON = 80
BASE = (0., 0.)

@dataclass
class Vehicle:
    name: str
    kind: str
    position: tuple
    speed: float                  # km/minute
    joules_per_km: float
    energy: float
    error: float                  # conservative localization radius, km
    sector: int
    state: str = 'idle'
    task: str | None = None
    destination: tuple = BASE
    propulsion: float = 0.
    maneuver: float = 0.
    returned: bool = False
    lost: bool = False

@dataclass
class Task:
    name: str
    site: tuple
    acquired: int
    received: int
    sector: int
    kind: str = 'investigation'
    owner: str | None = None
    status: str = 'pending'
    arrived: int | None = None


def distance(a, b):
    return hypot(a[0]-b[0], a[1]-b[1])


def run(loss=True, delayed=False, error=0.25, horizon=HORIZON):
    # Inputs are illustrative, not calibrated field parameters.
    vs = [Vehicle('auv', 'AUV', (0., 0.), 1., 12., 500., error, 0),
          Vehicle('glider', 'glider', (0., 0.), .5, 5., 300., error, 1),
          Vehicle('usv', 'USV', (0., 0.), 1.5, 18., 700., error, 2)]
    # Event locations are observation payloads, not hidden truth disclosed early.
    ts = [Task('inspection', (2., 0.), 0, 0, 0, 'inspection'),
          Task('event-a', (8., 0.), 2, 2 if not delayed else 12, 0),
          Task('event-b', (0., 6.), 2, 2, 1),
          Task('event-c', (6., 6.), 2, 2, 2)]
    log = []
    def record(t, event, **kw):
        log.append(dict(time=t, event=event, **kw))
    def release(v, t, reason):
        if v.task:
            task = next(x for x in ts if x.name == v.task)
            if task.status == 'assigned':
                task.status, task.owner = 'pending', None
                record(t, 'interruption', vehicle=v.name, task=task.name, reason=reason)
        v.task = None
    def feasible(v, task):
        # Worst-case distance includes uncertainty for outward and return legs.
        leg = distance(v.position, task.site)
        home = distance(task.site, BASE)
        detour = leg + home - distance(v.position, BASE)
        cost = (leg + home + 2*v.error)*v.joules_per_km + 8
        return detour <= 20 and cost <= v.energy
    for t in range(horizon + 1):
        # Loss removes the vehicle and its energy from service, without teleportation.
        if loss and t == 4:
            v = vs[1]
            release(v, t, 'vehicle_loss')
            v.lost, v.state = True, 'lost'
            record(t, 'loss', vehicle=v.name, position=v.position)
        for task in ts:
            if task.received == t:
                record(t, 'observation_received', task=task.name, acquired=task.acquired)
        # A later received position updates event-c; the old commitment is interrupted.
        if t == 5:
            task = next(x for x in ts if x.name == 'event-c')
            if task.status == 'assigned':
                vehicle = next(x for x in vs if x.name == task.owner)
                release(vehicle, t, 'updated_observation')
                vehicle.state = 'idle'
            task.site = (6., 7.)
            record(t, 'tracking_update', task=task.name, site=task.site)
        # Return decisions precede new assignment and enforce a bounded mission.
        if t == 45:
            for v in vs:
                if not v.lost:
                    release(v, t, 'return_to_base')
                    v.energy -= 4
                    v.maneuver += 4
                    v.state, v.destination = 'return', BASE
                    record(t, 'return', vehicle=v.name, energy=v.energy)
        if t < 45:
            for task in ts:
                if task.received > t or task.status != 'pending':
                    continue
                candidates = [v for v in vs if not v.lost and v.state == 'idle' and feasible(v, task)]
                if not candidates:
                    continue
                # Prefer sector owner, then travel distance, then stable vehicle identity.
                v = min(candidates, key=lambda x: (x.sector != task.sector, distance(x.position, task.site), x.name))
                task.owner, task.status = v.name, 'assigned'
                v.task, v.state, v.destination = task.name, task.kind, task.site
                v.energy -= 4
                v.maneuver += 4
                record(t, 'assign', vehicle=v.name, task=task.name, kind=task.kind,
                       reassigned=v.sector != task.sector, position=v.position, energy=v.energy)
        # One complete minute of movement; arrival is recorded at its end.
        if t == horizon:
            break
        for v in vs:
            if v.lost or v.state not in ('inspection', 'investigation', 'return'):
                continue
            remaining = distance(v.position, v.destination)
            step = min(v.speed, remaining)
            if step:
                v.position = tuple(a + (b-a)*step/remaining for a, b in zip(v.position, v.destination))
                expenditure = step*v.joules_per_km
                v.energy -= expenditure
                v.propulsion += expenditure
            if distance(v.position, v.destination) < 1e-9:
                if v.state == 'return':
                    v.returned, v.state = True, 'base'
                    record(t+1, 'arrive_base', vehicle=v.name, energy=v.energy)
                else:
                    task = next(x for x in ts if x.name == v.task)
                    task.status, task.arrived = 'completed', t+1
                    record(t+1, 'arrive_task', vehicle=v.name, task=task.name, position=v.position)
                    v.task, v.state = None, 'idle'
        # A gateway contact only occurs when truth geometry and uncertainty fit.
        # Gateways are fixed on the surface; the two contact circles overlap.
        for v in vs:
            if v.lost:
                continue
            reachable = [g for g, p in [('west', (2., 0.)), ('east', (8., 0.))]
                         if distance(v.position, p) + v.error <= 4.]
            selected = min(reachable, key=lambda g: distance(v.position, {'west': (2., 0.), 'east': (8., 0.)}[g])) if reachable else None
            prev = getattr(v, 'gateway', None)
            if selected != prev:
                record(t+1, 'handover', vehicle=v.name, previous=prev, gateway=selected, position=v.position)
                v.gateway = selected
            if t+1 == 8 and selected:
                record(t+1, 'rendezvous', vehicle=v.name, gateway=selected, position=v.position)
    return vs, ts, log
