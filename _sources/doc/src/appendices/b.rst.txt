Appendix B. Units, reference levels and conversions
====================================================

A number and its reference belong together. In particular, a decibel is a
ratio. ``dBm`` and ``dB re 1 µPa`` refer to different physical quantities.
Do not subtract one from the other to obtain a link margin.

.. list-table:: Frequent conversions
   :header-rows: 1

   * - Quantity
     - Conversion
     - Example or check
   * - Distance
     - 1 nautical mile = 1,852 m exactly.
     - 2 nautical miles = 3,704 m.
   * - Speed
     - 1 knot = 1,852 m/hour ≈ 0.5144 m/s.
     - 5 m/s ≈ 9.72 knots.
   * - Time
     - 1 ms = 0.001 s.
     - At 1,500 m/s, 100 ms of one-way travel corresponds to 150 m.
   * - Power
     - :math:`P_{\rm dBm}=10\log_{10}(P_{\rm W}/0.001)`.
     - 1 W = 30 dBm, −80 dBm = 10 pW.
   * - Power ratio
     - :math:`10\log_{10}(P_2/P_1)` dB.
     - Doubling power adds about 3.01 dB.
   * - Pressure ratio
     - :math:`20\log_{10}(p_2/p_1)` dB for RMS pressure amplitudes.
     - Doubling pressure adds about 6.02 dB.
   * - Field strength
     - dBµV/m is a voltage-per-metre level relative to 1 µV/m.
     - It is not received power in dBm without an antenna and receiver conversion.
   * - Absorption
     - 1 dB/km = 0.001 dB/m.
     - Multiply by the distance in the matching units.

Underwater acoustic pressure levels commonly use 1 µPa as reference. Include the reference and, for spectral levels, the bandwidth convention.
A spectral noise density must be integrated over receiver bandwidth in
linear units before comparison with signal power. Doubling a flat-noise
bandwidth adds about 3 dB of noise, not 3 dB of signal.

For the 25 kHz AIS and 16 kHz ASM example, equal flat noise density gives
:math:`10\log_{10}(16/25)=-1.94` dB for ASM relative to AIS. Different
bandwidths alone do not predict decoding. See :doc:`../users-guide/ocean-noise`,
:doc:`../users-guide/reception` and :doc:`../users-guide/radio-services`.
