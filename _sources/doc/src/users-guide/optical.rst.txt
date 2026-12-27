18. Underwater optical communications
=====================================

.. image:: ../chapter-art/users-guide/optical.webp
   :class: chapter-art
   :width: 100%
   :alt: A blue-green optical beam crosses clear water from a seabed transmitter to a vehicle’s receiver.

Light can carry short, fast underwater transfers, but water clarity and
pointing determine whether a receiver sees the beam. Calculate extinction
and geometry separately before choosing a sensitivity threshold.

Point an underwater optical link
--------------------------------

Underwater optical communication uses light rather than sound. Its higher
data rates can be useful over short distances, but absorption, scattering
and the alignment of the transmitter and receiver constrain the link.
Scattering redirects light. Absorption removes energy from the beam.

A fast optical transmitter can finish a transfer before a vehicle moves
out of view. But spending energy on a burst that misses the receiver
can erase that advantage. Compare joules per **delivered** reading over
the same observation period and include any waiting and retries.

A vehicle is 10 m from a sensor and the optical receiver reports
nothing. Check two things before increasing transmit power. How much
light survives the trip through the water? Is the receiver facing
the source?

The Beer–Lambert law describes the first effect. The extinction
coefficient :math:`c` combines absorption and scattering. Here
:math:`c` is measured in inverse meters and :math:`d` is the distance
in meters. Let :math:`P_{\text{beam}}(d)` be the power remaining in
the direct beam after travelling distance :math:`d`.

.. math::

   \frac{P_{\text{beam}}(d)}{P_{\text{beam}}(0)} = e^{-c d}
   \qquad
   L_{\text{ext,dB}}(d) = 10\log_{10}\!\left(e^{c d}\right) \approx 4.343\,c\,d

This ratio accounts for extinction alone. It does not yet include the
fraction of the beam collected by the receiver. The direct-beam
attenuation and collection geometry are discussed in
`Gkoura and colleagues' optical communications review
<https://doi.org/10.5772/67915>`_. The direct model excludes scattered
light that could still reach a physical receiver.

Try two values at 10 m. With c = 0.15 m⁻¹,
extinction costs about 6.5 dB. With c = 1.2 m⁻¹,
it costs about 52.1 dB. These examples isolate water clarity. They
exclude the effect of beam spread and receiver orientation.

.. figure:: maritime/optical-attenuation.svg
   :width: 100%
   :alt: Beer-Lambert extinction loss in decibels versus distance for pure ocean, clear ocean, coastal, and turbid harbor water.

   Pick a loss budget on the vertical axis and follow it horizontally.
   Where it meets each curve, read the corresponding distance below.
   The curves isolate extinction. Beam spreading further reduces the
   range for a given receiver. The water types label example
   coefficients. Measure the local value for a site study.

Now check alignment. At an axial distance :math:`d` along the beam,
a transmitter with half-angle :math:`\theta` illuminates a circle
of radius :math:`r = d\tan\theta` in the plane perpendicular to the beam.

.. figure:: maritime/beam.svg
   :width: 100%
   :alt: A receiver inside the transmitter beam can still face away from the source.

   Imagine rotating the receiver in place. It stays inside the beam
   but can turn far enough to lose sight of the source. The receiver's
   acceptance cone is its **field of view**.

At 10 m along the axis, a 20° half-angle gives a beam radius of
:math:`10\tan 20^\circ\approx 3.64` m. A receiver displaced 5 m
sideways is outside this fixed beam. More power cannot correct the
pointing error. Widening the beam can, at a price. The same watts
now illuminate more water.

How much light enters the receiver?
------------------------------------

Put the receiver back on the axis and aim it at the source. Picture
a sphere of radius :math:`d` around the transmitter. The beam lights
a cap on this sphere. Its area is :math:`\Omega d^2`, where the
**solid angle** :math:`\Omega=2\pi(1-\cos\theta)` measures how much
of the surrounding sky the cone covers, in steradians. This area
describes the spreading of power with range. The flat circle in the
previous calculation helped us test whether the receiver was inside
the beam.

If the transmitter distributes power uniformly per unit solid angle,
a small, directly facing aperture of area :math:`A` collects approximately
:math:`A/(\Omega d^2)` of the surviving power. In the far field used here,

.. math::

   P_{\text{rx}} = P_{\text{tx}}\,\frac{A}{\Omega d^2}\,e^{-cd}.

Try the :ref:`optical calculator <maritime-explorer-optical>` with
the settings from Step 3 of the tutorial. A 20° half-angle gives
0.379 steradians. At 10 m the beam covers 37.9 m² on the sphere.
The 0.01 m² aperture collects about 264 µW from a 1 W source before
extinction. Which of the following links clears a 10 µW threshold?

* At 0.32 m⁻¹ multiply by :math:`e^{-3.2}` to get **10.76 µW**.
* At 0.34 m⁻¹ multiply by :math:`e^{-3.4}` to get **8.81 µW**.

A change of less than 1 dB takes the second signal below threshold.
In the separate shore network in :doc:`Lab 1
</tutorials/maritime/doc/labs>`, two readings use light and one
uses sound. Raise extinction from 0.32 to 0.34 m⁻¹. Which reading
should still reach shore?

Test the two extinction coefficients with the receiver on the beam
axis. Keep the 20° half angle fixed. Then reduce that angle and ask
what would happen if the vehicle turned away. This calculation assumes
alignment throughout.

.. raw:: html
   :file: ../instruments/optical.html

Optical links in ARDORA
-----------------------

:ned:`OpticalPathLoss` models the direct beam we used to calculate
the power at the 10 m receiver. It also accounts for
the projected area when the receiver tilts. Outside the permitted
far field the model rejects the geometry. A zero there tells you
the calculation is out of range, even if a real receiver at close
quarters could detect light. For an optical link alone, run ``Survey``
in ``examples/underwateroptical``. To compare delivered bytes, try
``OpticalBearer`` and ``AcousticBearer`` in ``showcases/underwateroptical``.
An energy comparison also needs power consumption over the observation
interval for each bearer.

.. figure:: maritime/qtenv-underwateroptical.png
   :width: 78%
   :alt: Qtenv canvas of the underwater optical survey showcase showing the optical and acoustic network setup.

   Qtenv shows ``OpticalBearer`` in ``showcases/underwateroptical``.
   Attach acoustic and optical interfaces to separate radio media. Check
   the routing table to see which link carried the UDP packet.


Check your calculation
----------------------

At 10 m, compare the direct extinction factors for coefficients
0.1 and 0.2 per metre. They are :math:`e^{-1}` and :math:`e^{-2}`,
about 0.368 and 0.135. This excludes aperture and pointing losses.
At fixed range rotate transmitter and receiver independently in the
optical example. A receiver inside the beam can still point away from
it. A direct-path model does not predict light recovered after scattering.
Compare the resulting contact with sound in :doc:`hybrid`.
