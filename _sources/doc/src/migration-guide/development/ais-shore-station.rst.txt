Renaming an AIS shore station
=============================

.. image:: ../../chapter-art/photorealistic/ais-at-the-coast.svg
   :alt: Replace the AIS station type name and keep the existing connections.

The station on land has a new type. A wholesale rename can also change the
instance name and quietly break the settings that point to it.

In your Automatic Identification System (AIS) network, replace
``AisBaseStation`` with :ned:`AisShoreStation` in imports, submodule
declarations, derived types and INI strings. An instance named ``shore``
can keep its name, gate paths and parameter assignments.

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
