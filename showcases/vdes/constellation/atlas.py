# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compute sampled gateway reachability, propagation time and outages."""

import argparse
import heapq
import json
import math
from pathlib import Path

from generate_leo_pass import RE_KM
from network_study import earth_clear, elevation_deg, ground_ecef_m, sat_ecef_m


EARTH_RADIUS_M = RE_KM * 1000
# Widen the candidate region to absorb roundoff. The original geometric
# predicates decide visibility inside this narrow band at each horizon.
COSINE_TOLERANCE = 1e-12


def routes(sats, stations, mask, crosslinks=True):
    """Shortest geometric distance to any visible gateway, with next-hop indices."""
    best = [(math.inf, None, None)] * len(sats)
    if crosslinks:
        radius_squared = EARTH_RADIUS_M ** 2
        radii = [math.hypot(*sat) for sat in sats]
        horizons = [math.sqrt(max(0, radius ** 2 - radius_squared)) for radius in radii]
    heap = []
    for i, sat in enumerate(sats):
        for station, point in enumerate(stations):
            if elevation_deg(point, sat) >= mask:
                heapq.heappush(heap, (math.dist(point, sat), station, i, -1))
    while heap:
        distance, station, i, via = heapq.heappop(heap)
        if distance >= best[i][0]:
            continue
        best[i] = (distance, station, via)
        if crosslinks:
            x, y, z = sats[i]
            for j, other in enumerate(sats):
                if best[j][0] <= distance:
                    continue
                # Compare the central angle to the sum of both horizon angles.
                # Multiplying the cosine inequality by both radii removes division.
                dot = x * other[0] + y * other[1] + z * other[2]
                clearance = dot + horizons[i] * horizons[j] - radius_squared
                margin = COSINE_TOLERANCE * radii[i] * radii[j]
                if (radii[i] <= EARTH_RADIUS_M or radii[j] <= EARTH_RADIUS_M or
                        abs(clearance) <= margin or sats[i] == other):
                    clear = earth_clear(sats[i], other)
                else:
                    clear = clearance > 0
                if clear:
                    heapq.heappush(heap, (distance + math.dist(sats[i], other), station, j, i))
    return best


def _visible_cells(sat, users, rows, grid, mask):
    """Enumerate cells inside the satellite's spherical coverage cap."""
    x, y, z = sat
    radius = math.hypot(x, y, z)
    sin_lat, cos_lat = z / radius, math.hypot(x, y) / radius
    columns = 360 // grid
    center = (math.degrees(math.atan2(y, x)) + 180) / grid - 0.5
    elevation = math.radians(mask)
    max_angle = math.acos(EARTH_RADIUS_M * math.cos(elevation) / radius) - elevation
    limit = math.cos(max_angle)
    inside = (limit + COSINE_TOLERANCE) * EARTH_RADIUS_M * radius
    for row, (row_sin, row_cos) in enumerate(rows):
        # The spherical cosine rule gives the visible longitude span at this latitude.
        base, scale = sin_lat * row_sin, cos_lat * row_cos
        if base + scale < limit - COSINE_TOLERANCE:
            continue
        if scale <= COSINE_TOLERANCE:
            # At a pole every longitude has the same elevation to within roundoff.
            first, stop = 0, columns
        else:
            cos_delta = (limit - COSINE_TOLERANCE - base) / scale
            half_width = math.degrees(math.acos(max(-1, min(1, cos_delta)))) / grid
            first = math.ceil(center - half_width)
            stop = min(first + columns, math.floor(center + half_width) + 1)
        for column in range(first, stop):
            index = row * columns + column % columns  # Wrap at the date line.
            point = users[index]
            dot = x * point[0] + y * point[1] + z * point[2]
            if dot > inside or elevation_deg(point, sat) >= mask:
                yield index


def atlas(samples=24, step=180, grid=10, mask=10, crosslinks=True):
    if samples <= 0 or step <= 0 or grid <= 0 or 180 % grid or not 0 <= mask < 90:
        raise ValueError("Invalid sample count, time step, cell size or elevation mask")
    stations = [(38, -9), (1, 104), (21, -158), (-34, 18)]
    points = [ground_ecef_m(*site) for site in stations]
    cells = [dict(lat=90 - i * grid - grid / 2, lon=-180 + j * grid + grid / 2,
                  available=0, delay=0, outage=0, longest=0, stations=set())
             for i in range(180 // grid) for j in range(360 // grid)]
    users = [ground_ecef_m(c["lat"], c["lon"]) for c in cells]
    latitudes = (math.radians(c["lat"]) for c in cells[::360 // grid])
    rows = [(math.sin(lat), math.cos(lat)) for lat in latitudes]
    for tick in range(samples):
        sats = [sat_ecef_m(tick * step, altitude, tilt, plane * 60, slot * 45 + plane * 15)
                for altitude, tilt in [(850, 53), (1100, 87)]
                for plane in range(3) for slot in range(8)]
        costs = routes(sats, points, mask, crosslinks)
        best = [None] * len(users)
        for sat, (length, station, _) in zip(sats, costs):
            if not math.isfinite(length):
                continue
            for index in _visible_cells(sat, users, rows, grid, mask):
                option = (length + math.dist(sat, users[index]), station)
                if best[index] is None or option < best[index]:
                    best[index] = option
        for cell, choice in zip(cells, best):
            if choice:
                length, station = choice
                cell["available"] += 1
                cell["delay"] += length / 299792.458
                cell["outage"] = 0
                cell["stations"].add(station)
            else:
                cell["outage"] += step
                cell["longest"] = max(cell["longest"], cell["outage"])
    for cell in cells:
        count = cell.pop("available")
        delay = cell.pop("delay")
        cell.pop("outage")
        cell.update(coverage=count / samples, delay_ms=delay / count if count else None,
                    outage_s=cell.pop("longest"), stations=sorted(cell["stations"]))
    return dict(samples=samples, step_s=step, grid=grid, mask_deg=mask, stations=stations,
                crosslinks=crosslinks, cells=cells)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--direct", action="store_true")
    parser.add_argument("--samples", type=int, default=24)
    args = parser.parse_args()
    result = atlas(samples=args.samples, crosslinks=not args.direct)
    args.output.mkdir(parents=True)
    (args.output / "atlas.json").write_text(json.dumps(result, allow_nan=False))
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="900" height="1510">',
           '<rect width="100%" height="100%" fill="#061d2d"/>']
    for panel, (field, label, unit) in enumerate([("coverage", "Availability", "fraction"),
                                                 ("delay_ms", "Mean one-way propagation", "ms"),
                                                 ("outage_s", "Longest sampled outage", "s")]):
        top = panel * 500
        peak = max((c[field] or 0) for c in result["cells"])
        svg.append(f'<text x="15" y="{top+30}" fill="white" font-size="19">{label} · dark 0 to bright {peak:.2f} {unit} · grey unavailable</text>')
        for i, cell in enumerate(result["cells"]):
            value = cell[field]
            fraction = (value or 0) / peak if peak else 0
            color = "#626a76" if value is None else f"rgb(12,{int(40+195*fraction)},{int(72+116*fraction)})"
            svg.append(f'<rect x="{25*(i%36)}" y="{top+43+25*(i//36)}" width="24" height="24" fill="{color}">'
                       f'<title>{cell["lat"]}°, {cell["lon"]}° · {value} {unit}</title></rect>')
    (args.output / "atlas.svg").write_text("\n".join(svg + ["</svg>"]))


if __name__ == "__main__":
    main()
