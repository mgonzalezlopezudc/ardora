Contributor’s guide
===================

A ship reports three successful transfers. The shore application
receives nothing. In the :doc:`gateway experiment </doc/project/guide/experiments>`
you can produce this result by changing a single destination UDP port.

Turn that failure into a test. Keep the sender, workload and radio
settings fixed. Run once with the listening port and once with the
wrong port. If both runs pass a test for end-to-end delivery, the
test may be checking only the sender.

Use the :doc:`Developer’s guide <../developers-guide/ch-maritime>` to locate
the module and C++ files to edit. Use this guide to decide what contract to
preserve, how to derive tests before coding, and what claims your evidence can
support.

.. figure:: contribution-workflow.svg
   :width: 100%
   :align: center
   :alt: Five-stage workflow: state the claim and falsifier, locate the owner in NED and C++, derive tests from the spec, run project and protocol checks, and record documentation and evidence.

   The five checkpoints of an ARDORA contribution. Start by reproducing the
   current behavior and naming one observation that would falsify your change.

Find the right guide for your task
----------------------------------

.. list-table::
   :header-rows: 1
   :widths: 34 32 34

   * - What you need to do
     - Start here
     - Key artifact or check
   * - **Plan and validate a model change**
     - :doc:`/doc/project/guide/contribute`
     - ``make check-project``, ``make check-models``, ``make check-manual``
   * - **Identify module and queue owners**
     - :doc:`/doc/project/design/architecture`
     - NED boundary and event sequence
   * - **Write tests from a standard or contract**
     - :doc:`/doc/project/guide/derive-tests`
     - Positive, boundary, and negative cases
   * - **Update a published reference value**
     - :doc:`/doc/project/guide/change-a-baseline`
     - First divergent event + independent math
   * - **Classify claims and limitations**
     - :doc:`/doc/project/rule/scientific-modelling`
     - Five evidence tiers and exclusions

.. toctree::
   :maxdepth: 1

   /doc/project/guide/contribute
   /doc/project/requirement/scope
   /doc/project/design/architecture
   /doc/project/design/decisions
   /doc/project/rule/engineering
   /doc/project/rule/scientific-modelling
   /doc/project/guide/derive-tests
   /doc/project/guide/change-a-baseline
   /doc/project/guide/experiments
   /doc/project/domain/review
   /doc/project/guide/review

.. toctree::
   :caption: Domain requirements
   :maxdepth: 1

   /doc/project/domain/maritime-radio
   /doc/project/domain/underwater-communication
   /doc/project/domain/mobility-and-geography
   /doc/project/domain/delay-tolerant-networking
   /doc/project/domain/gateways
   /doc/project/domain/autonomy-and-energy

The `project index <https://github.com/mgonzalezlopezudc/ardora/blob/main/doc/project/README.md>`_
links the evidence, audit records and fixtures. Use ``doc/project/README.md``
in your checkout to match your revision.
