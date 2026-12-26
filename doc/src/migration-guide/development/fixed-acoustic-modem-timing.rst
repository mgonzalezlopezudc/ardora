Receiving a fixed-duration acoustic packet
==========================================

.. image:: ../../chapter-art/photorealistic/a-single-fixed-interval.svg
   :alt: Send one complete packet during the fixed 3.9 s interval and use a matching receiver.

A 32-byte report takes 3.9 s to send. Change the receiver’s bitrate to make
the arithmetic work and you still have a timing mismatch.

:ned:`FixedModemTimingTx` sends the whole packet in one fixed interval. If
`GenericRadio
<https://inet.omnetpp.org/docs/4.8/api/types/inet.physicallayer.wireless.generic.GenericRadio.html>`__
receives those packets in your network, replace that receiver with
:ned:`FixedAcousticModemRadio`.

.. code-block:: text

   import ardora.physicallayer.wireless.acousticmodemtiming.FixedAcousticModemRadio;

1. Keep the antenna mobility binding, receive mode and packet connections.
2. Remove the receiver type override and any generic transmitter bit rate,
   header length or preamble duration settings. The fixed interval already
   accounts for transmission time.
3. Tune the receiver analogue model to the link centre frequency and a
   4 kHz listening bandwidth. Carry over the old threshold and sensitivity.

Keep ``GenericRadio`` on ordinary generic links. The two types can
share one acoustic medium. The standalone build includes the fixed
timing model.
