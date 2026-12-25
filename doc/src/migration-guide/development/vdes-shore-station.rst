Renaming a VDES shore station
=============================

An old network can refer to ``VdesBaseStation`` in an import, a
submodule declaration, a derived type or an INI string. Use
:ned:`VdesShoreStation` in each place. Keep instance names, gate
paths and parameter assignments.

For example, the old import ``inet.node.vdes.VdesBaseStation``
becomes the following declaration.

.. code-block:: text

   import ardora.node.vdes.VdesShoreStation;

From the ARDORA root, pass the files you want to edit to the
renaming script. Replace the example paths with your own.

.. code-block:: shell

   python3 _scripts/migrate/rename_shore_stations.py Harbor.ned omnetpp.ini

The script changes complete AIS and VDES type names in place.
It leaves the package prefix intact. Update ``inet.node.vdes``
to ``ardora.node.vdes`` in the maritime import separately. Check
the resulting network against :doc:`/COMPATIBILITY`.
