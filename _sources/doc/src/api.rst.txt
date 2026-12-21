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

For example, open :ned:`AisVesselTracker` to see which observations update
a vessel track. Follow the
`tracker implementation <../../cpp/classinet_1_1ais_1_1AisVesselTracker.html>`_
to inspect how the tracker handles a report. The
:doc:`tracking showcase </showcases/ais/vesseltracking/doc/index>` compares
the resulting estimate with the vessel's simulated position.
