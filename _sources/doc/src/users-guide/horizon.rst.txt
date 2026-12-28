.. _radio-propagation-over-the-sea:

6. Antenna height, diffraction and the radio horizon
====================================================

.. image:: ../chapter-art/users-guide/horizon.webp
   :class: chapter-art
   :width: 100%
   :alt: A hilltop antenna overlooks a shorter antenna on the quay and a distant ship near the horizon.

Follow the ferry from :doc:`Chapter 2 <chart>` out of the harbour. At first the
crew can see the buildings ashore. As the ferry recedes, the waterfront
disappears while the hill behind it remains visible. What can we infer
about radio contact from that view?

Suppose the ferry is now 30 km offshore. Its antenna is 5 m above sea
level. The coast station can put its antenna on a 5 m pole at the quay
or on a hill 100 m above the sea. First work out whether a straight
line between the antennas clears the water. Then ask how much space
the radio wave needs around that line. The second question explains
why, in one experiment, raising an antenna just enough to clear the
radio horizon gains only 0.38 dB.

Draw the horizon from both ends
-------------------------------

Imagine watching a ship sail away. The hull disappears first and the
mast remains in view. Draw the last straight line from your eye to
the mast that just touches the sea. At the point of contact the line
is a **tangent**. It meets the radius of Earth at a right angle.

.. figure:: maritime/radio-horizon.svg
   :width: 700px
   :alt: A common tangent touches the sea 8 km from a 5 m antenna and 16 km from a 20 m antenna. Raising one antenna fourfold doubles its contribution to the horizon distance.

   Cover the shore end of the path. The ship contributes about 8 km.
   Uncover the shore end and add another 16 km. The diagram exaggerates
   height and curvature so you can see where the two paths meet.

Take one antenna at height :math:`h` above a sphere of radius :math:`R`.
The distance from Earth's centre to the antenna is :math:`R+h`.
Pythagoras gives the length :math:`d` of the tangent.

.. math::

   d^2=(R+h)^2-R^2=2Rh+h^2.

At mast heights the last term is tiny. Use :math:`R=6{,}371` km,
convert the height from metres to kilometres and take the square
root. For these short arcs the distance along the sea is nearly
the same as the tangent length. Adding both ends gives a convenient
rule, with heights in **metres** and distance in **kilometres**.

.. math::

   D_{\rm km}\approx 3.57\,(\sqrt{h_{\rm ship}}+\sqrt{h_{\rm shore}}).

Two 5 m antennas give about 16 km. Raise one to 20 m as in the
figure and the total becomes 24 km. To double one antenna's
contribution you must **quadruple its height**. The hill gives
about 44 km, enough for a straight path across our 30 km of sea.
Try the inverse problem before allowing for the atmosphere. How high
must the shore antenna be to reach 30 km with the ship antenna at 5 m?
Subtract the ship's contribution before squaring.

.. math::

   h_{\rm shore} \approx (30/3.57 - \sqrt{5})^2 \simeq 38\ \mathrm{m}.

At this height the straight path just grazes the sea. We have allowed
no clearance for the wave and made no prediction about received power.

Why the radio horizon moves
----------------------------

The air above the sea can change with height. A vertical change in
refractive index bends the ray. When the ray bends gently downwards
it can follow Earth's curvature a little farther. A useful way to
draw the same geometry is to straighten the ray and flatten the Earth
under it. This is the **effective Earth radius** approximation.

In the :doc:`propagation experiment
</showcases/wireless/maritimepropagation/doc/index>`,
:ned:`SphericalEarthDiffractionPathLoss` defaults to an effective
radius of :math:`4R/3`. Multiply our distances by
:math:`\sqrt{4/3}\approx 1.155`. The two 5 m antennas now have a
radio horizon of 18.43 km. Keep the ship at 5 m. What height would
just clear 30 km at shore?

The ship contributes 9.22 km. Shore must supply the remaining
20.78 km. With the new coefficient of 4.12 in place of 3.57,
the answer is :math:`(20.78/4.12)^2`, about **25.4 m**. This is
a model prediction. The factor depends on the atmosphere. A single
factor cannot describe every layer of warm or humid air over the sea.
See `ITU-R P.834 on atmospheric refraction
<https://www.itu.int/rec/R-REC-P.834/en>`_.

Clearance around the direct path
--------------------------------

A radio field is affected by the space around the line joining the
antennas, not just by obstacles on that line.
Imagine a point slightly to one side of that line. Add the distances
from the ship to the point and from the point to shore. If the detour
is half a wavelength longer than the direct path, the extra travel
shifts the phase by half a cycle. The surface of all such points
bounds the **first Fresnel zone**.

.. figure:: maritime/fresnel.svg
   :width: 720px
   :alt: A straight path clears the sea between a 5 m ship antenna and a 100 m shore antenna. At the midpoint the first Fresnel zone extends 118 m on either side of the ray, well into the sea.

   The broken orange path via the marked point is half a wavelength
   longer than the straight path. The shaded region shows the zone
   we would draw in free space. The sea intrudes into its lower half.
   For clarity the drawing stretches heights and ignores curvature.

Halfway along a path of length :math:`D` the detour consists of
two equal legs. At the zone boundary each leg has length
:math:`D/2+\lambda/4`. Applying Pythagoras again and dropping the
small term in :math:`\lambda^2` gives the midpoint radius

.. math::

   r_1 \approx \sqrt{\lambda D/4}.

At 162 MHz the wavelength is about 1.85 m. Halfway along this 30 km path, the
first Fresnel zone extends about **118 m** below the straight ray. Even with
the antenna on the hill, that ray is only about 53 m above a flat sea at the
midpoint. The sea therefore cuts into the zone even before we account for
Earth’s curvature.

**Diffraction** lets wave energy reach into a geometric shadow.
The smooth-Earth calculation also considers clearance while a
direct ray still exists. The midpoint example gives the scale of
the zone. The model evaluates the path geometry and the electrical
properties of the surface using `ITU-R P.526
<https://www.itu.int/rec/R-REC-P.526/en>`_. It does not impose a
binary cutoff at the horizon.

Modelling diffraction in ARDORA
---------------------------------

Open ``showcases/wireless/maritimepropagation/link-budget.ini``.
The ``SphericalEarth`` run inherits the following settings from
``SphericalEarthLink``. Both antennas start at 5 m. The longitude
difference sets the length of the path.

.. code-block:: ini

   *.radioMedium.pathLoss.typename = "SphericalEarthDiffractionPathLoss"
   *.transmitterMobility.initialAltitude = 5m
   *.receiverMobility.initialLongitude = 0.269796109deg
   *.receiverMobility.initialAltitude = 5m

Change ``*.receiverMobility.initialAltitude`` for the shore mast.
Keep frequency, power and coordinates fixed. The calculated horizon
crosses the ship's position between two of the runs.

Compare 25 and 26 m. Only the second clears the model's radio
horizon. Would you expect the power to jump?

.. figure:: maritime/mast-sweep.svg
   :width: 700px
   :alt: With the ship 30 km away the receiver gets minus 108.76 dBm at 25 m and minus 108.39 dBm at 26 m. The power rises gradually through the horizon height.

   Each dot is a separate run. Read the height of the antenna at
   shore along the bottom. The two highlighted runs straddle the
   radio horizon. The dashed horizontal line gives the free-space
   prediction with both antennas at 5 m.

Raising the antenna by that metre buys only **0.38 dB** using the
unrounded powers. Moving from the quay to the hill buys **24.32 dB**.
In the model some power reaches the quay even though the direct ray
is blocked. And a receiver on the hill still sees less power than the
free-space calculation predicts.

Which explanation fits a missing report?
------------------------------------------

* A report fades when the mast moves a few metres on a short link.
  Check the :doc:`phase of the sea reflection <reception>`. Raising
  the mast can weaken the signal at a particular distance.
* A report fades as the ship sails far offshore. Compare the antenna
  heights with the radio horizon, then :ref:`measure the power on
  the same route with and without diffraction <coastal-height-sweep>`.
* A strong report disappears only when the harbour gets busy.
  Check who else transmits in the same slot. A higher antenna can
  bring more competing ships into view as well as the one you want.

Check your calculation
----------------------

A ship and a shore station each have an antenna 20 m above the sea.
Estimate their geometric horizon with no atmospheric correction. Is a
40 km path geometrically clear? Repeat using an effective Earth radius
of :math:`4R/3`. Would either answer alone establish packet reception?

The geometric rule gives :math:`3.57(\sqrt{20}+\sqrt{20})`, or
about 31.9 km, so 40 km is beyond that horizon. Multiplication by
:math:`\sqrt{4/3}` gives about 36.9 km, still short of 40 km.
Diffraction can carry energy beyond the horizon, and reception also
depends on the budget, interference and receiver. Neither horizon
calculation alone establishes whether a packet arrives.

The example assumes a smooth sea and isotropic antennas. Before
applying it to a scenario, check which propagation model the radio
medium actually uses. A curved coastline on the display adds no
diffraction by itself. Next, choose a service and channel in :doc:`Chapter 7 <radio-services>` before
following an AIS report to coast stations that hear different neighbours.
