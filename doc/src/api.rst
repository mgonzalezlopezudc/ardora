Finding a module and its C++ implementation
===========================================

.. image:: chapter-art/photorealistic/beyond-the-last-fix.svg
   :alt: As a vessel moves beyond its last report the tracker extrapolates only up to the configured horizon.

A ship falls silent. Seventeen seconds later its position on the chart is
already marked stale, yet the symbol keeps moving. At 20 seconds the
prediction stops advancing. The position survives another five seconds.

**Find the three clocks.** In the ferry example each has its own setting.
Look up parameters, gates, signals and statistics in the network
description (NED). Follow the class into C++ to find the event that acts on
each setting.

* `NED modules, networks and messages <../../ned/index.html>`_ include
  optional models even if your local INET build excludes them.
* `C++ model groups <../../cpp/group__maritime.html>`_ organize the
  implementation by protocol and layer.
* `C++ class list <../../cpp/annotated.html>`_ includes the classes in
  ARDORA's source tree. They retain the ``inet`` namespace.

Trace a vessel report
----------------------

Open :ned:`AisShoreStation` and select **tracker** in the module diagram. On
the :ned:`AisVesselTracker` page find ``staleAfter``, ``predictionHorizon``
and ``expireAfter``. The :doc:`ferry example <users-guide/chart>` sets them to
15, 20 and 25 seconds respectively. The same tracker is available on
:ned:`AisVessel`.

Now open the `C++ tracker reference <../../cpp/classinet_1_1ais_1_1AisVesselTracker.html>`_.
The inheritance diagram shows ``ApplicationBase`` and ``cListener``.
The collaboration diagram shows where the observations live.
Follow ``getFreshness()`` and ``predictPosition()`` in the source.
A report 21 s old is stale and outside the prediction horizon.
The position has another four seconds before expiry.

Use the :doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>`
to compare a prediction with the simulated ship position. If you
change the horizon, look for the last available prediction as well
as the last received report.
