Appendix G. ARDORA configuration and module reference
=======================================================

Start from a complete example and change one responsibility at a time.
A node owns its interfaces and applications. The shared medium models
propagation and interference. Routes and application contacts then decide
where and when traffic is offered. A correct physical link alone cannot
supply a missing route or contact.

.. list-table:: Find the relevant configuration
   :header-rows: 1
   :widths: 23 30 28 19

   * - Task
     - Modules or parameters to inspect
     - Example and explanation
     - Diagnostic
   * - Direct acoustic exchange
     - :ned:`AcousticInterface`, :ned:`AcousticRadioMedium`, bitrate, frequency, bandwidth and propagation speed.
     - ``examples/acousticnetwork``, :doc:`../users-guide/ch-acoustic`.
     - Check both endpoints and the longest transmission duration accepted by the medium cache.
   * - Optical link
     - :ned:`OpticalPathLoss`, extinction, beam and receiver orientation.
     - ``examples/underwateroptical``, :doc:`../users-guide/optical`.
     - Check geometry and field of view as well as received power.
   * - AIS and VDES
     - :ned:`AisRadioPort`, :ned:`VdesVessel`, :ned:`VdesShoreStation`, :ned:`VdesRadioMedium`.
     - ``examples/ais`` and ``examples/vdes``, :doc:`../users-guide/ch-vdes`.
     - Check identity, tuned channel, time origin and shared-transmitter commitments.
   * - JANUS alert
     - :ned:`JanusNode`, :ned:`JanusRadio` and acoustic medium.
     - ``examples/janus``, :doc:`../users-guide/ch-janus`.
     - Separate listening, frame airtime and propagation.
   * - Store and forward
     - :ned:`BundleProtocolAgent`, ``BundleStore``, :ned:`BundleUdpCla`, peers, routes and contacts.
     - ``showcases/dtncollection``, :doc:`../users-guide/ch-bundles`.
     - Count admission, storage, expiry and distinct delivery independently.
   * - Channel replay
     - Endpoint bindings, linear power gain, delay and delay spread at each snapshot.
     - ``examples/acousticchannels``, :doc:`../users-guide/channel-models`.
     - Bind silent receivers too and check the snapshot used for each departure.

In the :doc:`one-packet trace <../development/61>` both ends use a
bit rate of 1,000 bit/s. The interface defaults are 11,520 Hz
centre frequency and 4,160 Hz bandwidth. The medium uses 1,500 m/s.
Those are scenario settings, not universal ocean properties. Compare the
resolved configuration of both runs before attributing a result to one
changed parameter. The :doc:`../developers-guide/ch-maritime` explains
implementation boundaries. :doc:`../migration-guide/index` covers changed
names and wiring.
