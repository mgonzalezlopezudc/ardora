Contributor’s guide
===================

.. image:: ../chapter-art/photorealistic/where-did-the-readings-go.svg
   :alt: The ship records three confirmations while the shore application sees no receipts. What should the test observe?

The ship reports three successful transfers. The shore application has an
empty log. You could spend the afternoon stepping through the radio and see
it work perfectly every time.

In the :doc:`gateway experiment </doc/project/guide/experiments>`, changing
a single UDP destination port produces exactly that result. Which end of
the link does your test believe?

Before changing a module, identify which event it controls and decide how
a test would detect a mistake. Use the :doc:`developer guide
<../developers-guide/ch-maritime>` to find the NED and C++ paths.

What would expose a faulty test?
--------------------------------

Keep the sender, readings and radio settings fixed. First use the port where
the shore application listens. Then send to an unused port. In both runs the
ship records three radio successes. At shore the application count falls from
three to zero.

A test for end-to-end delivery should distinguish those runs. If it passes
both, check whether it reads the ship’s completion counter. The :doc:`two
branches of the exchange </showcases/maritimegateway/freshness/doc/index>`
explain why that counter stays the same.

.. figure:: contribution-workflow.svg
   :width: 100%
   :align: center
   :alt: Five-stage workflow: state the claim and falsifier, locate the owner in NED and C++, derive tests from the spec, run project and protocol checks, and record documentation and evidence.

   The five checkpoints of an ARDORA contribution. Start by reproducing the
   current behavior and naming one observation that would falsify your change.

Making and checking a change in ARDORA
--------------------------------------

.. list-table::
   :header-rows: 1
   :widths: 34 32 34

   * - What you need to do
     - Start here
     - Key artifact or check
   * - **Build a new checkout**
     - :doc:`Reuse OMNeT++ and INET </install>`
     - :doc:`Check library paths and features </COMPATIBILITY>`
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
   * - **Design diagrams, plots and figures**
     - :doc:`/doc/project/guide/diagrams-and-figures`
     - Ten figure types, palette, icons and checklist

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
   /doc/project/guide/diagrams-and-figures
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

Show the equipment in a diagram
-------------------------------

See :doc:`/doc/project/guide/diagrams-and-figures` for the complete taxonomy of
ARDORA visual assets, shared canvas and color tokens, and type-by-type design
rules.

Use the icons in ``images/ardora/svg/flat/`` whenever a figure represents a
ship, buoy, sensor or other object in ARDORA. Keep a short label beside the
icon to explain its role. In the :doc:`arrival timeline <../users-guide/sharing>`,
the two receive rows show the same buoy. The labels tell you which sensor
sent each packet. The bars tell you when it reached the buoy.

On a plot, put the icon beside the label if it would obscure a measurement.
Keep the point or tick that marks the exact position or time.

To add a buoy to an SVG, take the file name ``buoy.svg``, drop the extension
and prefix the name with ``ardora-``. Set the position and size in the
diagram's coordinates.

.. code-block:: xml

   <use href="#ardora-buoy" x="20" y="12" width="44" height="44"/>

From the repository root, embed the artwork in the figure. For example,
to refresh the icons in the slant range diagram, run

.. code-block:: console

   $ python3 doc/embed_icons.py doc/src/users-guide/slant-range.svg

The script embeds one copy of each icon so the figure also works when
opened on its own. Run it again after changing the icons or their source
artwork. When regenerating a plot, keep its ``<use>`` elements and check
the placement at the width readers will see in the manual.

For a complete example, reproduce the :doc:`two-sender comparison
<../development/70>` and trace its checks back to the implementation.
