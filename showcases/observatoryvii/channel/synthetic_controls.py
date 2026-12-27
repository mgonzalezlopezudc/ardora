#!/usr/bin/env python3
"""Illustrative perturbations, deliberately separate from solver and simulator output."""
import json
import math

# Fixed on-axis field; rotate only the small pickup normal. This simple projection
# is not a mutual-inductance solver and has no off-axis or conductive-water model.
angles = (0, 45, 90)
coil_projection = {str(a): math.cos(math.radians(a)) ** 2 for a in angles}
# Beer-Lambert power factor with all geometry held fixed: illustrative coefficients.
optical = {str(c): math.exp(-c * 10) for c in (0.0, 0.1, 0.2)}
if not (coil_projection["0"] == 1 and abs(coil_projection["45"] - 0.5) < 1e-14):
    raise ValueError('coil_projection["0"] == 1 and abs(coil_projection["45"] - 0.5) < 1e-14')
if not (coil_projection["90"] < 1e-30):
    raise ValueError('coil_projection["90"] < 1e-30')
if not (optical["0.0"] == 1 and optical["0.0"] > optical["0.1"] > optical["0.2"]):
    raise ValueError('optical["0.0"] == 1 and optical["0.0"] > optical["0.1"] > optical["0.2"]')
print(json.dumps({"coil_power_projection": coil_projection,
                  "optical_power_factor_at_10m": optical,
                  "kind": "synthetic analytical perturbations"}, indent=2))
