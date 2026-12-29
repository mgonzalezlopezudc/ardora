# SPDX-License-Identifier: LGPL-3.0-or-later
"""Order-independent outage fields and one-way, synthetic JANUS link budgets."""

from dataclasses import dataclass
from math import hypot, isfinite, log10
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/maritime"))
from paired_campaign import uniform

MODES = ("independent", "temporal", "spatial", "sector", "spatiotemporal")
CHIP_S = 26 / 4160
FRAME_S = 176 * CHIP_S


@dataclass(frozen=True)
class Channel:
    """True for service, with fixed marginal loss and 8x8 row-major sectors."""

    seed: int
    mode: str
    loss: float = 0.25
    persistence: float = 0.75

    def __post_init__(self):
        if self.mode not in MODES or not 0 <= self.loss <= 1 or not 0 <= self.persistence <= 1:
            raise ValueError("invalid channel mode or probability")

    def __call__(self, frame, site, attempt=0):
        if any(type(x) is not int or x < 0 for x in (frame, site, attempt)):
            raise ValueError("expected nonnegative integer frame, site and attempt")
        if self.mode == "sector":
            site -= site % 64
        elif self.mode in ("spatial", "spatiotemporal"):
            # Top-left site of a fixed 2x2 tile contributes its independent draw.
            site -= (site // 8 % 2) * 8 + site % 2
        if self.mode != "independent":
            attempt = 0
        if self.mode in ("temporal", "spatiotemporal"):
            # Walk back to the last refresh. Skipping an opportunity must not
            # alter the channel, including on an out-of-order replay.
            if self.persistence == 1:
                frame = 0
            while frame and uniform(self.seed, "retain", frame, site) < self.persistence:
                frame -= 1
        return uniform(self.seed, "outage", frame, site, attempt) >= self.loss


@dataclass(frozen=True)
class Reception:
    success: bool
    delay_s: float
    snir_db: float
    per: float
    power_dbm: float
    spread_s: float


def _gain(distance_m):
    # AcousticPathLoss defaults at 11.52 kHz, calibrated to unity at 1 m.
    f2 = 11.52 ** 2
    absorption = .11 * f2 / (1 + f2) + 44 * f2 / (4100 + f2) + .000275 * f2 + .003
    d = max(1., distance_m)
    return d ** -1.5 * 10 ** (-absorption * (d - 1) / 10000)


def receive(distance_m, draw, *, noise_dbm=-84., tx_dbm=-30., speed_mps=1500.,
            surface_power=0., radial_mps=0., offset_s=0.):
    """Single stationary link. delay_s excludes the 1.1 s frame and any echo tail.

    The image source is 40 m above the receiver (both endpoints 20 m deep).
    Doppler and residual chip timing are optional effective-power penalties.
    """
    if not all(map(isfinite, (distance_m, draw, noise_dbm, tx_dbm, speed_mps,
                              surface_power, radial_mps, offset_s))) or not (
            0 <= distance_m <= 100_000 and 0 <= draw < 1 and speed_mps > 0
            and 0 <= surface_power <= 1 and abs(offset_s) < CHIP_S):
        raise ValueError("invalid range, draw, power, speed or synchronization offset")
    gain = _gain(distance_m)
    spread = 0.
    if surface_power:
        image = hypot(distance_m, 40.)
        spread = (image - distance_m) / speed_mps
        gain += surface_power * _gain(image)
        if spread >= FRAME_S or gain > 1:
            raise ValueError("outside native multipath support")
        gain *= FRAME_S / (FRAME_S + spread)
    # Sensitivity is a minimum over the whole arrival. With one echo the
    # weaker of the two isolated leading/trailing segments controls it.
    minimum = surface_power * _gain(image) if surface_power else gain
    shift_hz = 11520 * radial_mps / speed_mps
    gain /= 1 + (shift_hz / 20) ** 2
    gain *= (1 - abs(offset_s) / CHIP_S) ** 2
    power = tx_dbm + 10 * log10(gain)
    snir = power - noise_dbm
    # JanusPerReception contrast table. A subthreshold packet cannot decode.
    per = min(1., max(0., (10 - snir) / 5))
    if tx_dbm + 10 * log10(minimum) < -90:
        per = 1.
    return Reception(draw >= per, distance_m / speed_mps, snir, per, power, spread)
