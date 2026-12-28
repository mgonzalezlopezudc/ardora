Appendix E. Acoustic and optical model equations
=================================================

These equations support link-budget checks. They do not by themselves
establish frame delivery. Noise, interference, receiver settings and packet
timing also matter.

Acoustic direct path
--------------------

For range :math:`d` and reference distance :math:`d_0` in metres,
frequency :math:`f` in kHz and spreading exponent :math:`k`, the direct
path loss in dB for :math:`d>d_0` is

.. math::

   L = 10k\log_{10}(d/d_0) + \alpha(f)(d-d_0)/1000,

   \alpha(f)=\frac{0.11f^2}{1+f^2}+\frac{44f^2}{4100+f^2}
               +2.75\times10^{-4}f^2+0.003.

Here :math:`\alpha` is Thorp absorption in dB/km. The model returns zero
loss at or inside :math:`d_0`. At 12 kHz, 1 km, :math:`d_0=1` m and
:math:`k=1.5`, loss is about 46.64 dB. The exponent is a choice, not a
measurement inferred from depth. Thorp is an empirical approximation. See
:doc:`the acoustic loss calculation <../users-guide/acoustic-loss>` and its cited primary treatment.

At constant sound speed :math:`c`, leading-edge travel time is :math:`d/c`.
For a vertical path through layers, divide each layer's thickness
:math:`h_i` by its sound speed :math:`c_i` and add the times.
For example, 150 m at 1,500 m/s followed by 145 m at 1,450 m/s
takes 0.100 + 0.100 = **0.200 s**. An oblique path can also bend. See
:doc:`Chapter 20 <../users-guide/channel-models>` for the different propagation models.

Optical direct beam
-------------------

At distance :math:`d`, extinction coefficient :math:`c_e` in m⁻¹ gives
power factor :math:`e^{-c_e d}` and loss :math:`4.343c_e d` dB. For a
beam with power uniform per unit solid angle, half-angle :math:`\theta`,
solid angle :math:`\Omega=2\pi(1-\cos\theta)` and a small facing aperture
:math:`A`,

.. math::

   P_{\rm rx}=P_{\rm tx}\frac{A}{\Omega d^2}e^{-c_e d}.

At 10 m, :math:`c_e=0.32` m⁻¹, 20° half-angle, 0.01 m² aperture and
1 W transmitted, this gives about 10.76 µW. At 0.34 m⁻¹ it gives about
8.81 µW, on opposite sides of a 10 µW threshold. The calculation assumes
alignment and the far field. It excludes light recovered after scattering.
See :doc:`Chapter 18 <../users-guide/optical>` for pointing and model validity.
