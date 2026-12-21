Contributor’s guide
===================

What observation would show that your change works? A ship may report
three successful transfers while the shore application receives nothing.
The :doc:`gateway experiment </doc/project/guide/experiments>` reproduces
both outcomes by changing one destination port.

Use the :doc:`Developer’s guide <../developers-guide/ch-maritime>` to
locate the module to change. Use this guide to decide what to preserve,
how to test it and what you can claim from the result.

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
