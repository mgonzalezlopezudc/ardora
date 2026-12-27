Appendix I. Installation, compatibility and migration
======================================================

Use the :doc:`installation guide </install>` for the current commands and
:doc:`compatibility notes </COMPATIBILITY>` for the supported dependency
combination. Build OMNeT++, INET and ARDORA in compatible modes and load the
required environments in the shell that will run the examples. Record the
versions and build mode with results. Optional visualization and analysis
dependencies are needed only for the examples that call for them.

For a first check, follow the :doc:`one-hop tutorial
</tutorials/maritime/doc/index>` through Step 1. Confirm that the
buoy receives all three readings before changing a radio model.
If the run fails, start with the symptom below.

.. list-table:: Troubleshooting order
   :header-rows: 1

   * - Symptom
     - First check
   * - Command or shared library unavailable
     - Environment setup in the active shell and whether matching release or debug builds exist.
   * - Unknown NED type or duplicate registration
     - Project loading and the compatibility guide. Load one copy of the maritime classes.
   * - A configuration opens but produces no traffic
     - Run number, application start times, routes, contact windows and radio wiring.
   * - A 3D example fails while a 2D example runs
     - Optional INET visualization features and their dependencies before rebuilding.
   * - A migrated receiver stays silent
     - Its input connections and selected tuning, sensing and data channels, not only its renamed type.

For an old ``inet.node.ais.AisBaseStation`` model, the migration guide
starts with ``ardora.node.ais.AisShoreStation``. Preserve the instance
name when existing settings address that instance, then check wiring and
rebuild. Shared types can still belong to INET. The
:doc:`../migration-guide/index` links subsystem-specific notes for AIS,
VDES, acoustic timing, gateways and bundle security. Migrate one station
and test it before changing the rest of a network.
