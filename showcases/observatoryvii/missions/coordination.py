# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independent geometric localization and coordinated-contact controls."""
from math import hypot, sqrt

ANCHORS = ((0., 0.), (10., 0.), (0., 10.))

def ranges(point, biases):
    return [hypot(point[0]-x, point[1]-y)+b for (x,y),b in zip(ANCHORS,biases)]

def locate(measurements, bound):
    """Linearized three-circle fix and rigorous rectangular range-error bound."""
    if len(measurements) != 3 or bound < 0 or any(r < bound for r in measurements):
        raise ValueError('invalid ranges or bound')
    r0,r1,r2 = measurements
    estimate = ((100+r0*r0-r1*r1)/20, (100+r0*r0-r2*r2)/20)
    # Each coordinate is monotone in r0 and oppositely monotone in r1/r2.
    # Paired extremes: minimum uses the lower first and upper second range.
    low = [(100+(r0-bound)**2-(r+bound)**2)/20 for r in (r1,r2)]
    high = [(100+(r0+bound)**2-(r-bound)**2)/20 for r in (r1,r2)]
    radius = hypot(max(estimate[0]-low[0],high[0]-estimate[0]),
                   max(estimate[1]-low[1],high[1]-estimate[1]))
    return estimate, radius

def localization(delay=0, bound=.1):
    truth = (4.,3.)  # scorer input; controller sees only ranges and publication time
    observed = ranges(truth, (.05,-.08,.04))
    estimate, radius = locate(observed,bound)
    published = 3+delay
    # The controller decides at minute 4 and must hold without a published fix.
    action = 'investigate' if published <= 4 and hypot(*estimate)+radius <= 5.5 else 'hold'
    return {'truth': truth, 'range_measurements': observed, 'range_error_bound': bound,
            'acquired': 3, 'published': published, 'decision_time': 4,
            'estimate': estimate, 'radius': radius, 'action': action,
            'actual_error': hypot(estimate[0]-truth[0],estimate[1]-truth[1])}

def rendezvous(collector_energy=100., gateway_energy=100., late=False):
    """Two moving participants execute a booked meeting; units km, min, J.

    Initial agreement at t=0 commits both to (4,0) at t=4. The collector
    returns to base and the gateway returns to (8,0). Admission includes
    propulsion, one maneuver, and the complete two-minute transfer.
    """
    initial_collector, initial_gateway = collector_energy, gateway_energy
    # Each travels 8 km in total. Transfer costs 2 J per participant per minute.
    required_collector, required_gateway = 8*6+4+4, 8*4+4+4
    admitted = collector_energy >= required_collector and gateway_energy >= required_gateway
    trace = [{'time': 0, 'event': 'booking', 'meeting': (4.,0.), 'time_slot': [4,6],
              'accepted': admitted}]
    if not admitted:
        return {'admitted': False, 'collector_energy': collector_energy, 'gateway_energy': gateway_energy,
                'collector_cost': 0., 'gateway_cost': 0., 'trace': trace}
    collector_energy -= 4
    gateway_energy -= 4
    previous = 'west'
    transferred = 0
    for t in range(11):
        # Late arrival misses the entire booked window; no retroactive transfer.
        gt = max(0,t-(3 if late else 0))
        cp = (min(t,4) if t <= 6 else max(0,4-(t-6)),0.)
        gp = (8-min(gt,4) if gt <= 6 else min(8,4+(gt-6)),0.)
        reachable = [(name,dist) for name,dist in [('west',hypot(cp[0],cp[1])),
                     ('east',hypot(cp[0]-gp[0],cp[1]-gp[1]))] if dist <= 3]
        current = min(reachable,key=lambda x:(x[1],x[0]))[0] if reachable else None
        if current != previous:
            trace.append({'time': t, 'event':'handover', 'previous':previous, 'gateway':current,
                          'collector_position':cp, 'east_position':gp})
            previous = current
        if 4 <= t < 6 and hypot(cp[0]-gp[0],cp[1]-gp[1]) <= .01:
            transferred += 1
            collector_energy -= 2
            gateway_energy -= 2
            trace.append({'time':t, 'event':'transfer_minute', 'collector_position':cp,'gateway_position':gp})
        if t < 10:
            next_t=t+1
            next_gt=max(0,next_t-(3 if late else 0))
            next_cp=(min(next_t,4) if next_t <= 6 else max(0,4-(next_t-6)),0.)
            next_gp=(8-min(next_gt,4) if next_gt <= 6 else min(8,4+(next_gt-6)),0.)
            collector_energy -= abs(next_cp[0]-cp[0])*6
            gateway_energy -= abs(next_gp[0]-gp[0])*4
    return {'admitted': True, 'transferred_minutes': transferred, 'collector_position':cp,
            'gateway_position':gp, 'collector_energy':collector_energy, 'gateway_energy':gateway_energy,
            'collector_cost':initial_collector-collector_energy, 'gateway_cost':initial_gateway-gateway_energy,
            'trace':trace}
