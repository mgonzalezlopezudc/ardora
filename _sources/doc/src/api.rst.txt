Model and C++ references
========================

Start with the model definition to find the parameters, gates and signals
of a module. Follow the C++ class when you need to see how it handles an
event.

* `NED modules, networks and messages <../../ned/index.html>`_ include
  optional models even if your local INET build excludes them.
* `C++ model groups <../../cpp/group__maritime.html>`_ organize the
  implementation by protocol and layer.
* `C++ class list <../../cpp/annotated.html>`_ includes the classes in
  ARDORA's source tree. They retain the ``inet`` namespace.

Trace a vessel report
----------------------

Open :ned:`AisVessel` and select **tracker** in the module diagram.
The :ned:`AisVesselTracker` page lists the parameters that determine when
a position becomes stale or expires.

In the `C++ tracker reference <../../cpp/classinet_1_1ais_1_1AisVesselTracker.html>`_,
the inheritance diagram shows the two base classes, ``ApplicationBase``
and ``cListener``. The collaboration diagram shows where the tracker stores
its per-vessel observations. Use the
:doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>` to compare
the tracker's estimate with the vessel's simulated position.
