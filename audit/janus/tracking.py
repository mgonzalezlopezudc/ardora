"""Offline Band A monitor. One dominant frame per mono 48 kHz recording."""
from dataclasses import dataclass

import numpy as np
from scipy import fft, signal

from modem import crc
from waveform import CHIP, FREQUENCIES, PREAMBLE, RATE, render, viterbi


@dataclass(frozen=True)
class Reception:
    frame: bytes
    start: float
    quality: float
    scales: tuple[float, ...]
    end: float
    equalized: bool


def _pairs(start, count):
    i = np.arange(start, start + count) % 1872
    b = 2 ** (i % 12 + 1) % 13
    return 2 * (((i // 156 + 1) * b + i // 12 % 13 * b**2) % 13)


# Each nominal tone completes an integer number of cycles per chip.
OSC = np.exp(-2j * np.pi * FREQUENCIES[:, None] * np.arange(CHIP) / RATE)


def _search(x):
    """Scan all possible onsets on a 50-sample grid using overlapping spectra."""
    hop = 50
    windows = np.lib.stride_tricks.sliding_window_view(x, CHIP)[::hop]
    # Restrict the stored spectrum to the shifted JANUS band. Include a
    # whole preamble of overlap across tiles in long recordings.
    best = (0., 0, 1.)
    for base in range(0, len(windows), 4096):
        w = windows[base:base + 4096 + 200]
        if len(w) < 182:
            break
        power = np.abs(fft.rfft(w, n=2 * CHIP, axis=1)[:, 114:174])**2
        power /= np.maximum(CHIP * np.einsum('ij,ij->i', w, w)[:, None] / 2, 1e-25)
        for scale in 1 + np.arange(-8, 9) * .0025:
            shifts = np.rint(np.arange(32) * CHIP / (hop * scale)).astype(int)
            bins = np.rint(FREQUENCIES[PREAMBLE] * scale / 80).astype(int) - 114
            n = min(4096, len(w) - shifts[-1])
            if n <= 0:
                continue
            score = np.zeros(n)
            for offset, k in zip(shifts, bins):
                score += power[offset:offset+n, k]
            index = int(score.argmax())
            if score[index] > best[0]:
                best = (score[index], (base + index) * hop, scale)
    return best[0] / 32, best[1], best[2]


def _sample(x, start, scale, count):
    # Cubic interpolation avoids the severe fractional-delay loss of a
    # two-point interpolator at the upper edge of the passband.
    t = start + np.arange(count * CHIP) / scale
    i = np.floor(t).astype(int)
    a = t - i
    i = np.clip(i, 1, len(x)-3)
    y0, y1, y2, y3 = x[i-1], x[i], x[i+1], x[i+2]
    y = y1 + .5*a*(y2-y0 + a*(2*y0-5*y1+4*y2-y3 + a*(3*(y1-y2)+y3-y0)))
    y[(t < 0) | (t >= len(x))] = 0
    return y.reshape(count, CHIP)


def _rate_error(block, bins):
    # The phase advance between the centers of the chip halves estimates
    # residual Doppler. Weight by coherence, with no supplied velocity.
    halves = (block * OSC[bins]).reshape(len(bins), 2, CHIP // 2).sum(axis=2)
    cross = halves[:, 1] * halves[:, 0].conj()
    return np.angle(cross.sum()) * RATE / (np.pi * CHIP * FREQUENCIES[bins].mean())


def _sync(x, start, scale):
    for step in (10, 2):
        seq = _sample(x, start, scale, 32)
        scale *= 1 + np.clip(_rate_error(seq, PREAMBLE), -.003, .003)
        seq = _sample(x, start - 60 / scale, scale, 33).ravel()
        offsets = np.arange(0, 121, step)
        shifts = np.lib.stride_tricks.sliding_window_view(seq, 32 * CHIP)[offsets]
        corr = np.einsum('ijk,jk->ij', shifts.reshape(len(offsets), 32, CHIP), OSC[PREAMBLE])
        start += (offsets[np.argmax((abs(corr)**2).sum(axis=1))] - 60) / scale
    return float(start), float(scale)


def _equalize(x, start, scale):
    """Estimate a regularized inverse filter from the known preamble alone."""
    # Fit the complex channel on overlapping sections. Short windows trade
    # delay resolution for averaging over different hops. Align to the
    # acquired path, so an earlier echo can also be represented.
    n = 2048
    pilot = render(PREAMBLE)
    actual = _sample(x, start, scale, 32).ravel()
    def spectra(y):
        frames = np.lib.stride_tricks.sliding_window_view(y, n)[::256]
        return fft.rfft(frames * np.hanning(n), axis=1)
    tx, rx = spectra(pilot), spectra(actual)
    weight = (abs(tx)**2).sum(axis=0)
    channel = (rx * tx.conj()).sum(axis=0) / (weight + .001 * weight.max())
    power = abs(channel)**2
    inverse = channel.conj() / (power + max(.04 * power.max(), 1e-24))
    # Center the two-sided filter before linear convolution, avoiding wrap.
    kernel = fft.fftshift(fft.irfft(inverse)) * np.hanning(n)
    grid = _sample(x, start, scale, int(np.ceil((len(x)-start)*scale/CHIP))).ravel()
    return signal.fftconvolve(grid, kernel)[n//2:n//2+len(grid)]


class _Clock:
    def __init__(self, x, start, scale, track):
        self.x, self.start, self.scale, self.track = x, start, scale, track
        self.scales = [scale]
        self.chip = 32
        self.cursor = start + self.chip * CHIP / scale

    def read(self, count):
        soft = []
        while count:
            size = min(count, 12)
            if self.cursor + (size-.5) * CHIP / self.scale > len(self.x):
                return None
            first = _pairs(self.chip, size)
            block = _sample(self.x, self.cursor, self.scale, size)
            def energies(data):
                return np.abs(np.einsum('ij,ikj->ik', data, OSC[first[:, None] + [0, 1]]))**2
            power = energies(block)
            if self.track:
                bins = first + power.argmax(axis=1)
                error = np.clip(_rate_error(block, bins), -.002, .002)
                # Compare early and late matched filters for independent
                # chip clock correction. Limit the loop gain on weak chips.
                scores = []
                for lag in (-24, 24):
                    shifted = _sample(self.x, self.cursor + lag/self.scale, self.scale, size)
                    scores.append(np.sum(abs(np.einsum('ij,ij->i', shifted, OSC[bins]))**2))
                correction = 42 * (scores[1]-scores[0]) / (sum(scores) + 1e-24)
                self.cursor += correction / self.scale
                self.scale *= 1 + .72 * error
            self.cursor += size * CHIP / self.scale
            self.scales.append(float(self.scale))
            soft.extend(power[:, 1] - power[:, 0])
            self.chip += size
            count -= size
        return np.asarray(soft)


def receive(samples, *, track=True, equalize=False, suffix=False):
    """Detect one baseline and, for v4 011-02, infer the cargo size on air.

    suffix=True explicitly selects the legacy toolkit's terminated trellis.
    Unknown applications return the CRC-checked baseline only.
    """
    x = np.asarray(samples, dtype=float)
    if x.ndim != 1 or not np.isfinite(x).all():
        raise ValueError('Expected finite mono samples')
    if len(x) < 170 * CHIP:
        return None
    quality, start, scale = _search(x)
    if quality < .015:
        return None
    start, scale = _sync(x, start, scale)
    if equalize:
        grid = _equalize(x, start, scale)
        clock = _Clock(grid, 0, 1, track)
    else:
        clock = _Clock(x, start, scale, track)
    metrics = clock.read(144)
    if metrics is None:
        return None
    frame = viterbi(metrics, suffix=suffix)
    if frame[0] >> 4 != (3 if suffix else 4) or crc(frame[:7], 0x107) != frame[7:]:
        return None
    if not suffix and frame[1] == 11 and frame[2] >> 2 == 2:
        data = int.from_bytes(frame[2:7], 'big') & ((1 << 34) - 1)
        if not frame[0] & 4 or data >> 33 or data & 7 or (data >> 11 & 255) == 255:
            return None
        exponent = data >> 24 & 3
        length = (0, 32, 96, 224)[exponent] + ((1 + (data >> 19 & 31)) << exponent)
        index = data >> 26 & 127
        reservation_ms = 160 * (((16 + index % 16) << (index // 16)) - 14)
        if length < 3 or reservation_ms < 100 * (length + 1):
            return None
        metrics = clock.read(16 * (length + 1))
        if metrics is None:
            return None
        cargo = viterbi(metrics)
        if crc(cargo[:-2], 0x18005) != cargo[-2:]:
            return None
        text = cargo[:-2].rstrip(b"\0")
        if not text or not text.isascii() or b"\0" in text:
            return None
        frame += cargo
    rates = tuple(float(r * scale if equalize else r) for r in clock.scales)
    end = start + clock.cursor / scale if equalize else clock.cursor
    return Reception(frame, start, quality, rates, float(end), equalize)
