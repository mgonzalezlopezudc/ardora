Finding a module and its C++ implementation
===========================================

.. image:: chapter-art/photorealistic/beyond-the-last-fix.svg
   :alt: As a vessel moves beyond its last report the tracker extrapolates only up to the configured horizon.

A ship stops reporting. The shore station keeps drawing its track
for a while. Which setting controls that behaviour, and where does
the simulation decide to stop predicting the position?

Use the network description (NED) to find parameters, gates, signals
and statistics. Follow a class into C++ to see which event changes
its state. The two references describe the same model from different
sides.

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
