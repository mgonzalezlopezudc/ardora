Appendix C. Coordinate systems and geographical calculations
============================================================

Before calculating distance, write down the coordinate system, axis direction,
units and datum for both endpoints. Latitude and longitude are angles.
Subtracting degrees does not directly give a distance in metres.

.. list-table:: Choose the calculation
   :header-rows: 1

   * - Problem
     - Useful calculation
     - Boundary
   * - Short surface leg
     - On a sphere, northing ≈ :math:`R\Delta\phi` and easting ≈ :math:`R\cos\phi\,\Delta\lambda`, angles in radians.
     - Local approximation. Longitude scale varies with latitude. Use a geographic model for long legs.
   * - Underwater path
     - For horizontal separation :math:`h` and vertical difference :math:`\Delta z`, slant range is :math:`\sqrt{h^2+\Delta z^2}`.
     - This is a straight geometric path, not a refracted ray.
   * - Bottom clearance
     - With elevations positive upward and one datum, vehicle elevation minus bottom elevation.
     - Check bathymetry along the whole route and account for uncertainty.
   * - Ground velocity
     - Add velocity through water and current as vectors.
     - Heading alone does not determine course over ground.

For example, 300 m horizontal separation and 40 m vertical separation
produce a slant range of about 302.65 m. At a uniform 1,500 m/s the
one-way propagation time is about 0.2018 s. A frame's reception completion
also includes its airtime. The geometric result does not predict it.

At latitude 43.45° a 0.005° northward and 0.010° westward change is
approximately 555 m north and 806 m west using 111 km per latitude degree.
The local straight-line distance is approximately 979 m. The actual track
may be longer if the vessel turned between fixes. For the full worked example
and depth conventions see :doc:`../users-guide/chart`. For effects of
currents on an underwater mission see :doc:`../users-guide/vehicle-motion`.
