Receiving a fixed-duration acoustic packet
==========================================

The transmitter :ned:`FixedModemTimingTx` sends the service packet
directly in one 3.9 s interval. If your network receives those packets
with `GenericRadio <https://inet.omnetpp.org/docs/4.8/api/types/inet.physicallayer.wireless.generic.GenericRadio.html>`__,
replace that receiver with :ned:`FixedAcousticModemRadio`.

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
