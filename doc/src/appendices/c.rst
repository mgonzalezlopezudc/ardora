Appendix C. Coordinate systems and geographical calculations
============================================================

Before calculating distance, check the units, axis directions and
reference surface for both endpoints. Latitude and longitude are
angles. A degree of longitude spans less water near the poles than
at the equator because the circles of latitude get smaller.

For a short leg, let :math:`R` be Earth's radius in metres and
:math:`\phi` the latitude at the midpoint. Take the change in
latitude :math:`\Delta\phi` as positive northward and the change
in longitude :math:`\Delta\lambda` as positive eastward. Multiply
angles in degrees by :math:`\pi/180` before using the formulas.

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

For a quick check at latitude 43.45°, use the rounded scale of
111 km per degree of latitude from :doc:`the chart exercise <../users-guide/chart>`.
A change of 0.005° north gives 0.005 × 111,000 = **555 m north**.
A change of 0.010° west gives an eastward component of
:math:`-0.010 \times 111{,}000 \cos(43.45^\circ)`, about **−806 m**.
Using the rounded components gives
:math:`\sqrt{555^2 + 806^2} \approx 979` m. The actual track
may be longer if the vessel turned between fixes. For the full worked example
and depth conventions see :doc:`the chart exercise <../users-guide/chart>`. For effects of
currents on an underwater mission see :doc:`the vehicle motion example <../users-guide/vehicle-motion>`.
