# SPDX-License-Identifier: LGPL-3.0-or-later
"""Ideal coherent BPSK reference and state-energy arithmetic controls.

This does not calibrate a physical modem. Eb/N0 is not receiver SNIR.
"""
import math
import random


def per(db, bits=136):
    ebno = 10**(db/10)
    ber = .5 * math.erfc(math.sqrt(ebno))
    return -math.expm1(bits * math.log1p(-ber))


def scalar_errors(sigma, trials, rng):
    # Independent Gaussian detector samples, transmitted symbol +1.
    failures = 0
    for _ in range(trials):
        error = False
        for _ in range(136):
            if 1 + sigma*rng.gauss(0, 1) < 0:
                error = True
        failures += error
    return failures


def trial_errors(db, trials, seed):
    rng = random.Random(seed)
    sigma = math.sqrt(1 / (2 * 10**(db/10)))
    try:
        import numpy as np
    except ImportError:
        return scalar_errors(sigma, trials, rng)

    # Preserve random.Random's seeding and gauss() draw order. Each packet
    # consumes 68 complete Box-Muller pairs, so no spare draw crosses a batch.
    version, state, spare = rng.getstate()
    if version != 3 or len(state) != 625 or spare is not None:
        return scalar_errors(sigma, trials, rng)
    stream = np.random.RandomState(0)
    stream.set_state(('MT19937', state[:-1], state[-1], 0, 0.0))
    failures = 0
    for start in range(0, trials, 512):
        draws = stream.random_sample((min(512, trials-start), 68, 2))
        angle = draws[:, :, 0] * math.tau
        radius = np.sqrt(-2 * np.log(1 - draws[:, :, 1]))
        # A single bit below zero fails the packet. Only the smaller of
        # the two samples from each pair can determine its minimum.
        minimum = radius * np.minimum(np.cos(angle), np.sin(angle))
        margin = 1 + sigma * minimum.min(axis=1)
        if np.any(np.abs(margin) < 1e-12):
            # Resolve decisions sensitive to vector math rounding with libm.
            return scalar_errors(sigma, trials, rng)
        failures += int(np.count_nonzero(margin < 0))
    return failures


def energy(initial, segments):
    if initial < 0 or any(duration < 0 or power < 0 for duration, power in segments):
        raise ValueError('negative duration, power or initial energy')
    return initial - sum(duration*power for duration, power in segments)


def main():
    if not __debug__:
        raise SystemExit("Run this checker without Python optimization so that all assertions execute.")
    trials = 10000
    for db in (0, 4, 8):
        expected = per(db)
        failures = trial_errors(db, trials, 143+db)
        observed = failures/trials
        # Six binomial standard deviations, plus one count for rounding.
        tolerance = 6*math.sqrt(expected*(1-expected)/trials)+1/trials
        if abs(observed-expected) > tolerance:
            raise AssertionError('Gaussian detector diverges from reference')
        print(f'Eb/N0={db} dB: reference PER={expected:.8f}, '
              f'Gaussian detector={failures}/{trials}, tolerance={tolerance:.6f}')
    assert per(0) > per(4) > per(8)
    # Deliberately treating dB as a linear power ratio gives a different answer.
    wrong_ber = .5*math.erfc(math.sqrt(8))
    wrong_per = -math.expm1(136*math.log1p(-wrong_ber))
    assert abs(wrong_per-per(8)) > .01
    # Independent check of the existing 10 s runtime fixture's published result.
    # 3.9 s TX, 2 s RX, remaining 4.1 s idle, with synthetic watts.
    result = energy(100, [(3.9,8), (2,.5), (4.1,.1)])
    assert math.isclose(result, 67.39, abs_tol=1e-12)
    # WHOI 250029 steady-state figure: identical 0.82 W idle and receive.
    # This is a calculation from manufacturer specification, not a measured trace.
    assert math.isclose(energy(100, [(8,.82), (2,.82)]), 91.8, abs_tol=1e-12)
    assert not math.isclose(energy(100, [(8,.00082), (2,.00082)]), 91.8, abs_tol=.01)
    for segments in ([(-1, .82)], [(1, -.82)]):
        try: energy(100, segments)
        except ValueError: pass
        else: raise AssertionError('negative energy input accepted')
    print(f'Synthetic runtime fixture arithmetic residual={result:.2f} J; '
          'specified steady-state receive/idle 10 s residual=91.80 J')

if __name__ == '__main__':
    main()
