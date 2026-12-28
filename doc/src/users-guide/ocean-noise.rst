16. Ambient noise and interference
==================================

.. image:: ../chapter-art/users-guide/ocean-noise.webp
   :class: chapter-art
   :width: 100%
   :alt: A hydrophone hangs below the foaming wake of a passing cargo ship as a squall sweeps across the sea.

A receiver hears the wanted signal together with background noise and
other transmissions. Compare powers in the same bandwidth and at the
same receiver reference point before forming a ratio.

What would a hydrophone measure?
--------------------------------

A hydrophone converts fluctuations in water pressure into an electrical
signal. It is the underwater counterpart of a microphone. A modem
specification may quote a
**source level** referenced to a distance of 1 m. This describes
the sound radiated in a particular direction, often inferred from
measurements farther away. The electrical power drawn from the battery
is a separate quantity. See
`how source level is defined <https://dosits.org/science/advanced-topics/source-level/>`_.

Try a one-way budget using only pressure levels. Suppose the signal at
the hydrophone has a root-mean-square pressure of 1 Pa. Relative to
1 micropascal its level is :math:`20\log_{10}(10^6)=120` dB. The
noise spectrum is flat at 60 dB relative to 1 µPa²/Hz across a
1,000 Hz receiver band.

1. Integrate the noise. The band contains 1,000 times the mean-square
   pressure in one hertz. Add :math:`10\log_{10}(1000)=30` dB to get
   90 dB relative to 1 µPa².
2. The signal level expressed as mean-square pressure has the same
   numerical value, since :math:`10\log_{10}((10^6)^2)=120`.
   Subtract the band noise to get **30 dB signal-to-noise ratio**.
3. Double the listening bandwidth while keeping all the original
   signal in the band and admitting only extra noise. The ratio falls
   to about **27 dB**. A wider band can support faster signalling, but
   the receiver pays for listening to it.

These are assumed levels. To compare with ARDORA's watts you need the
model's pressure-to-power convention. An acoustic pressure level in dB
cannot be read as dBm. The calculation below follows the conversion and replaces the flat
noise with a frequency-dependent spectrum.

What else does the hydrophone hear?
------------------------------------

Ship engines, surface waves, turbulence and thermal motion contribute
noise. A Wenz-style spectrum describes how noise power is distributed
over frequency. Each source can dominate a different part of the band.
The curves below show pressure spectral density referenced to one
square micropascal per hertz. The signal power in a simulation may
instead be expressed in watts or dBm. Subtracting these numbers directly
would mix different physical quantities and bandwidths.

Follow the flat spectrum from the calculation above through
:ned:`AcousticBackgroundNoise`. A level of 60 dB relative to
1 µPa²/Hz corresponds to :math:`10^6\times 10^{-12}=10^{-6}` Pa²/Hz.
For a travelling plane wave, divide mean-square pressure by the
acoustic impedance of the water (density times sound speed) to get
intensity. The model uses 1,025 kg/m³ and 1,500 m/s and takes the
numerical result as its power density. Thus the example gives

.. math::

   N_0 = \frac{10^{-6}}{1025\times1500}
       \approx 6.50\times10^{-13}\ \mathrm{W/Hz}.

Integrating over 1,000 Hz gives about 0.650 nW, or **−61.9 dBm**.
The conversion implicitly uses a unit area. Predicting electrical
power at a real hydrophone would also require its response and the
receiver electronics. The actual noise model sums the components in
linear units in 10 Hz bins from 1 to 50 kHz, so the spectrum can vary
across the band. Keep the receiver band within this modelled range.

With other transmitters active, include their in-band interference
too. Divide wanted power by the sum of noise and interference powers
to obtain the signal-to-noise-and-interference ratio (SNIR),
:math:`S/(N+I)`.

Which ratio would you use if absorption varies across the band?
Averaging the ratio in each frequency slice can give a different
answer from dividing two integrated powers. Work through the
:doc:`two-slice example </showcases/acoustic/doc/index>` to see
why the mean can improve while the weakest slice gets worse.

.. figure:: maritime/acoustic-physics-curves.svg
   :width: 100%
   :align: center
   :alt: Left: Thorp acoustic absorption coefficient in dB/km versus frequency, highlighting the JANUS and 45 kHz bands. Right: Wenz ambient noise spectral density for calm and rough seas.

   Compare the shaded bands on the left. Moving to a higher carrier
   can increase absorption even where ambient noise falls on the right.
   Read the two plots together before choosing a carrier. The full
   curves illustrate the equations beyond the explorer's selectable band.

.. _ug:acoustic:carrier:

Should you move to a quieter band?
-----------------------------------

A designer offers two equally powerful modems, one at 12 kHz and
one at 25 kHz. Which gives more signal above the noise? Set both
to 10 W in the :ref:`acoustic calculator <maritime-explorer-acoustic>`.
Keep its 4 kHz bandwidth, wind speed of 5 m/s, shipping activity
of 0.5 and spreading factor of 1.5.

* **Listen with both modems.** The 12 kHz band contains −71.12 dBm of
  noise. The 25 kHz band contains −77.27 dBm. At equal received power,
  25 kHz would give you **6.15 dB more** signal-to-noise ratio (SNR).
* **Now send the same power.** The 12 kHz carrier loses 1.645 dB/km to
  absorption. The 25 kHz carrier loses 6.105 dB/km. Every kilometre
  costs the higher carrier an **extra 4.46 dB**. Both signals suffer
  the same spreading loss at the same distance, so it cancels when
  you take their difference.

.. figure:: maritime/carrier-choice.svg
   :width: 690px
   :alt: At one kilometre the SNR at 25 kHz is 1.70 dB higher. The two bands tie at 1.38 km. At two kilometres the SNR at 12 kHz is 2.76 dB higher.

   Read the vertical axis as SNR at 25 kHz minus SNR at 12 kHz.
   Crossing zero means the receivers have equal SNR. Both can still
   hear a strong signal there.

Divide 6.15 dB by 4.46 dB/km. About **1.38 km** beyond the 1 m
reference, absorption has used up the entire advantage. Try both
carriers at 1 km and 2 km. At the shorter range you should see
66.2 dB at 25 kHz and 64.5 dB at 12 kHz. At the longer range the
order reverses, with **55.6 dB at 25 kHz** and **58.3 dB at 12 kHz**.

This calculation uses absorption at the centre of each band and
integrates noise across it. Changing wind, bandwidth, transducer
response or available transmit power can move the crossing. An
SNR comparison alone says nothing about which modem can carry
more bits per second.

Return to 12 kHz at 1 km with 4 kHz bandwidth. Raise the wind speed
from 5 to 10 m/s. The noise rises from −71.1 to −64.2 dBm while
the signal stays at −6.6 dBm. Restore the wind to 5 m/s and double
the bandwidth to 8 kHz. This time the noise rises to −67.8 dBm.
Why a little more than the 3 dB expected for flat noise? The wider
band reaches down to 8 kHz, where the model predicts stronger wave
noise. The calculator keeps the total signal power fixed.

.. raw:: html
   :file: ../instruments/acoustic.html

Check your calculation
----------------------

If wanted power is 10 nW, noise is 1 nW and interference is 4 nW,
the signal-to-noise-and-interference ratio is 10/(1+4) = 2, or about
3.01 dB. Adding the dBm values of individual powers would not give
the correct denominator. These are simultaneous in-band powers at one
receiver. Next, :doc:`Chapter 17 <ch-acoustic>` uses a receiver model to turn
channel conditions into a packet decision.
