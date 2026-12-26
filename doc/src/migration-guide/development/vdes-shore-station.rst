Renaming a VDES shore station
=============================

.. image:: ../../chapter-art/photorealistic/vdes-at-the-coast.svg
   :alt: Replace the VDES shore station type name and keep its connections.

An old harbour scenario can point every parameter at the right station and
still fail to load. Check the type in your VHF Data Exchange System (VDES)
network first.

Replace ``VdesBaseStation`` with :ned:`VdesShoreStation` in imports,
submodule declarations, derived types and INI strings. Leave the instance
named ``shore`` in place so its gate paths and parameter assignments still
work.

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
