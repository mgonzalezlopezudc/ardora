14. Underwater acoustic propagation
===================================

.. image:: ../chapter-art/users-guide/acoustic-loss.webp
   :class: chapter-art
   :width: 100%
   :alt: Spreading sound fronts fade between a yellow acoustic beacon and a distant receiver in open water.

Sound spreads as it travels and water absorbs some of its energy. A
loss budget predicts the received level along a specified path. It does
not determine whether the modem decodes the resulting frame.

Where did the power go?
------------------------

Move the receiver twice as far away in open water. If the same acoustic
power crosses a sphere with twice the radius, it spreads over four
times the area. A receiver of fixed area collects a quarter as much,
a loss of about 6 dB, even before the water absorbs any energy.

1. **Geometric spreading** gives a loss of
   :math:`10 k \log_{10}(d/d_0)` dB relative to range :math:`d_0`.
   Spherical spreading uses :math:`k=2`. If boundaries confine the
   energy to a layer of fixed height, the idealized wavefront resembles
   a cylinder and :math:`k=1`. The intermediate value 1.5 is a modelling
   choice. Depth alone does not determine the exponent.
2. **Absorption** converts sound energy into heat through chemical
   relaxation (boric acid and magnesium sulfate) and water viscosity. For
   frequency :math:`f` in kHz (above a few hundred hertz), Thorp's empirical
   formula gives the absorption coefficient :math:`\alpha(f)` in dB/km.

   .. math::

      \alpha(f) = \frac{0.11\,f^2}{1 + f^2}
                + \frac{44\,f^2}{4100 + f^2}
                + 2.75\times 10^{-4}\,f^2 + 0.003

   ARDORA measures **both** losses relative to :math:`d_0`.
   With distances in metres and :math:`d > d_0`, the model uses

   .. math::

      A_{\mathrm{dB}}(d,f) = 10 k \log_{10}(d/d_0)
                             + \alpha(f)\,(d-d_0)/1000.

   At or inside the reference distance the model returns zero loss.
   This convention avoids predicting unlimited gain at short range.

The absorption and noise approximations used here are also described in
`Stojanovic's analytical treatment
<https://web.mit.edu/millitsa/www/resources/pdfs/wuw37-stojanovic.pdf#page=2>`_.
These empirical curves are approximations, not site measurements.

Try the :doc:`physics explorer </tutorials/maritime/doc/explorer>`
at 12 kHz over 1 km. With :math:`k=1.5` and a 1 m reference, spreading
costs 45 dB. Absorption adds about 1.645 dB/km over 999 m, giving
**46.64 dB** in total (46.6 dB on the display). Doubling the distance adds about 4.52 dB of
spreading and another 1.645 dB of absorption. Which term would you
expect to dominate after several more doublings?
At a fixed frequency, absorption loss in decibels grows linearly with
distance. Spreading loss grows logarithmically, so absorption eventually
dominates if the same model still applies at that range.

Keep the carrier at 12 kHz. Change only the distance from 1,000 to
2,000 m. At 1,500 m/s the travel time doubles from 666.7 ms to
1.33 s. The loss rises from 46.6 to 52.8 dB. That extra 6.2 dB
leaves roughly a quarter of the power received at 1 km.
We will return to the noise controls in :doc:`Chapter 16 <ocean-noise>`.

.. raw:: html
   :file: ../instruments/acoustic.html

A Coruña — A short path under the hull
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The harbour instrument is 15 m below the model surface. The ship's
modem is 2 m below it. When they are about 57 m apart horizontally,
the direct path is about 58.4 m. Divide by 1,500 m/s. A hydrophone
can hear the first disturbance after **39 ms**. Put that time on
the second row of your voyage log. Leave the time of receipt ashore
blank.

Check the geometry in the :doc:`rotating cross-section
</showcases/underwater/coruna/doc/index>` at **04:46** of simulated
time. The receiver moves with the vessel. The dashed reflected path
in the drawing is a teaching aid. The packet run uses only the direct
path. In the next chapter we work out what a second path could change.

Check your calculation
----------------------

At fixed frequency, how much spreading loss is added when distance
increases from 100 m to 1 km with exponent 1.5? The ratio is ten, so
the increase is 15 dB. Add absorption for the extra 900 m separately.
This comparison assumes the same reference distance and propagation
regime. The :ref:`acoustic calculator <maritime-explorer-acoustic>`
lets you check both terms. Follow additional paths in :doc:`Chapter 15 <multipath>`.
