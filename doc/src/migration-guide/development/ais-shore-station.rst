Renaming an AIS shore station
=============================

An old network can refer to ``AisBaseStation`` in an import, a
submodule declaration, a derived type or an INI string. Use
:ned:`AisShoreStation` in each place. Keep instance names, gate
paths and parameter assignments.

For example, the old import ``inet.node.ais.AisBaseStation``
becomes the following declaration.

.. code-block:: text

   import ardora.node.ais.AisShoreStation;

From the ARDORA root, pass the files you want to edit to the
renaming script. Replace the example paths with your own.

.. code-block:: shell

   python3 _scripts/migrate/rename_shore_stations.py Harbor.ned omnetpp.ini

The script changes complete AIS and VDES type names in place.
It leaves the package prefix intact. Update ``inet.node.ais``
to ``ardora.node.ais`` in the maritime import separately. Check
the resulting network against :doc:`/COMPATIBILITY`.
