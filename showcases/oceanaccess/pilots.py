#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Replay clock, receiver schedule and relay choices on OceanAccess captures."""

import argparse
from pathlib import Path
from statistics import linear_regression

from check import NS, Trial, near, ns, require


def estimate(exchanges):
    """MU-Sync phase 1 with an immediate responder and local initiator."""
    require(len(exchanges) >= 2, "two exchanges required")
    require(all(d > a and c >= b for a, b, c, d in exchanges), "invalid turnaround")
    x, y, _, _ = zip(*exchanges)
    require(all(b > a for a, b in zip(x, x[1:])) and all(b > a for a, b in zip(y, y[1:])),
            "unordered probe timestamps")
    initial = linear_regression(x, y).slope
    delay = [((d - a) - (c - b) / initial) / 2 for a, b, c, d in exchanges]
    require(min(delay) > 0, "impossible round trip")
    rate, offset = linear_regression([a + dt for a, dt in zip(x, delay)], y)
    return rate, offset, (delay[-1] - delay[0]) / (x[-1] - x[0])


def clock(trial, moving):
    # Reconstruct missing local receive ticks only in the fixture adapter.
    def local(t_ns):
        return 250_000_000 + (t_ns * 1000020 // 10**9) * 1000

    queries = trial.frames("tx", 2, 2)
    responses = trial.frames("rx", 3, 2)
    require(len(queries) == len(responses) == 2, "incomplete probe set")
    exchanges = []
    for query, answer in zip(queries, responses):
        require(query[4] == answer[5] and answer[3:5] == (1, 2), "probe correlation")
        near(query[5], local(query[0]), 1000, "send tick reconstruction")
        exchanges.append((query[5] / NS, answer[6] / NS, answer[6] / NS, local(answer[0]) / NS))
    rate, offset, delay_slope = estimate(exchanges)
    held = trial.frames("rx", 1, 2)[-1]
    require(held[5] == 4 and held[0] > responses[-1][0], "missing later beacon")
    reading = trial.metrics[2, "holdoutLocal"]
    near(ns(reading), local(held[0]), 1000, "holdout clock reconstruction")
    error = rate * reading + offset - held[0] / NS
    near(1 / rate, 1.000020, 1e-6, "delay-corrected clock rate")
    near(delay_slope, .001 if moving else 0, 1e-6, "delay trend")
    near(error, 0, 75e-6 if moving else 3e-6, "held-out receive time")
    print(f"motion={moving} skew={(1 / rate - 1) * 1e6:.3f} ppm "
          f"delay trend={delay_slope * 1e3:.6f} ms/s error={error * 1e6:.3f} us")


FRAME = ns(.01)
GUARD = ns(.001)


def union_length(intervals):
    end = total = 0
    for start, stop in sorted(intervals):
        require(0 <= start < stop, "invalid receiver window")
        total += max(0, stop - max(start, end))
        end = max(end, stop)
    return total


def schedule(offered, delays, reserve):
    """Steady-state sink over [8,12) s. Intervals are integer ns, half open."""
    listen, transmit, arrivals = [], [], []
    for index, (start, peer) in enumerate(offered):
        arrival = start + delays[peer]
        if reserve:
            rev = ns(8.5) + index * 2 * FRAME
            grant = ns(8.56) + index * 2 * FRAME
            require(rev - delays[peer] >= ns(8), "early reservation")
            listen.append((rev - GUARD, rev + FRAME + GUARD))
            transmit.append((grant, grant + FRAME))
            # Both payloads are pending before this cycle. Grants serialize the two arrivals.
            arrival = max(arrival, arrivals[-1] + 2 * FRAME if arrivals else 0)
            require(grant + FRAME + 2 * delays[peer] <= arrival, "grant too late")
        arrivals.append(arrival)
        listen.append((arrival - GUARD, arrival + FRAME + GUARD))
    accepted = [peer for i, (_, peer) in enumerate(offered)
                if all(i == j or abs(a - arrivals[i]) >= FRAME for j, a in enumerate(arrivals))]
    if reserve:
        for i, peer in enumerate(accepted):
            ack = max(arrivals) + (2 + 2 * i) * FRAME
            require(ack + FRAME + delays[peer] <= ns(12), "ack beyond cycle")
            transmit.append((ack, ack + FRAME))
    rx, tx = union_length(listen), union_length(transmit)
    require(tx == len(transmit) * FRAME and union_length(listen + transmit) == rx + tx, "half-duplex violation")
    require(min(listen)[0] >= ns(8) and max(listen)[1] <= ns(12), "outside cycle")
    energy = (rx * .75 + tx * 2 + (4 * NS - rx - tx) * .008) / NS
    return accepted, rx, tx, energy


def access(fixed, case, trial):
    # Derive stable one-way delays from isolated query observations.
    departures = {f[1]: f[0] for f in fixed.frames("tx", 2)}
    delays = {f[3]: f[0] - departures[f[3]] - FRAME for f in fixed.frames("rx", 2, 1)}
    require(delays == {2: ns(.5), 3: ns(.1)}, "unexpected delay profile")
    offered = [(t, peer) for t, peer, *_ in trial.frames("tx", 4)]
    require([peer for _, peer in offered] == [2, 3], "expected two offers")
    for reserve in (False, True):
        accepted, rx, tx, joules = schedule(offered, delays, reserve)
        require(accepted == ([2, 3] if reserve or case == "Separate" else []), "incorrect arrivals")
        expected_rx = .048 if reserve else .012 if case == "Collision" else .0221
        near(rx, ns(expected_rx), 0, "listening windows")
        require(tx == (4 * FRAME if reserve else 0), "sink control airtime")
        print(f"{case} reserve={reserve} accepted={accepted} listen={rx / 1e6:.3f} ms "
              f"transmit={tx / 1e6:.3f} ms sink={joules:.7f} J")


def forward(trial, source, at, lifetime, energy=None):
    """Replay one HELLO round and strict sink-hop or depth progress."""
    depth = {f[1]: f[4] for f in trial.frames("tx", 7)}
    heard = {(dst, src) for t, dst, _, src, _, mm, *_ in trial.frames("rx", 7)
             if t <= at < t + lifetime and depth[src] == mm}
    links = {node: {other for src, other in heard if src == node and (other, src) in heard}
             for node in depth}
    # Idealized synchronous sink advertisements. One hop per round.
    rank = {4: 0}
    for hop in range(1, len(depth)):
        rank.update({node: hop for node, peers in links.items() if node not in rank and peers & rank.keys()})
    path = [source]
    while path[-1] != 4:
        node = path[-1]
        if energy is None:
            options = [p for p in links[node] if rank.get(p, 255) < rank.get(node, 255)]
            key = lambda p: (rank[p], depth[p], p)
        else:
            options = [p for p in links[node] if depth[p] < depth[node] and energy.get(p, 0) > 0]
            key = lambda p: (-energy[p], depth[p], p)
        if not options:
            break
        chosen = min(options, key=key)
        require(chosen not in path, "repeated forwarding")
        path.append(chosen)
    return path


def routing(trials):
    energy = {1: 9, 2: 5, 3: 2, 4: 10}
    for case, expected in (("Recovery", [1, 2, 3, 4]), ("Shortcut", [1, 3, 4]),
                           ("Removed", [1]), ("Stale", [1])):
        lifetime = ns(.2 if case == "Stale" else 2)
        ranked = forward(trials[case], 1, NS, lifetime)
        greedy = forward(trials[case], 1, NS, lifetime, energy)
        require(ranked == expected and greedy == (expected if case == "Shortcut" else [1]), case)
        print(f"{case} sink rank={ranked} energy/depth={greedy}")
    for joules, expected in [(9, [2, 1, 3, 4]), (1, [2, 3, 4])]:
        path = forward(trials["Shortcut"], 2, NS, ns(2), {**energy, 1: joules})
        require(path == expected, "energy ordering did not change")
        print(f"Shortcut origin=2 peer 1={joules} J energy/depth={path}")


def boundaries(trial):
    # A 50 ms responder turnaround on a 2x clock must be divided by two.
    rate, offset, _ = estimate([(1, 2.2, 2.3, 1.25), (2, 4.2, 4.3, 2.25)])
    near(rate, 2, 1e-12, "turnaround rate")
    near(offset, 0, 1e-12, "turnaround correction")
    delays = {2: ns(.5), 3: ns(.1)}
    for gap, expected in ((FRAME - 1, []), (FRAME, [2, 3])):
        accepted, *_ = schedule([(ns(10), 2), (ns(10.4) + gap, 3)], delays, False)
        require(accepted == expected, "overlap boundary")
    oldest = min(f[0] for f in trial.frames("rx", 7))
    require(forward(trial, 1, NS, NS - oldest) == [1], "expired reverse link")
    require(forward(trial, 1, NS, NS - oldest + 1) == [1, 2, 3, 4], "fresh reverse link")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path)
    args = parser.parse_args()
    cases = "Receding Expire Fixed Collision Separate Recovery Shortcut Removed Stale".split()
    trials = {case: Trial(args.captures, case) for case in cases}
    clock(trials["Expire"], False)
    clock(trials["Receding"], True)
    for case in ("Collision", "Separate"):
        access(trials["Fixed"], case, trials[case])
    routing(trials)
    boundaries(trials["Recovery"])


if __name__ == "__main__":
    main()
