Appendix F. Standards and implemented coverage
===============================================

A standard describes a larger system than any particular simulation.
Choose the edition and feature first, then inspect the model and its
validation evidence for that feature. A successful demonstration of one
message or path is not a conformance claim for the complete standard.

For example, a ship may decode an AIS position report correctly
even if its transmitter chooses an occupied slot for its own report.
Check the message fields and the access decision separately.
The table points to the first experiment to inspect for each claim.

.. list-table:: Starting points for supported areas
   :header-rows: 1
   :widths: 20 30 27 23

   * - Specification
     - Book example
     - Evidence to inspect
     - Scope caution
   * - `ITU-R M.1371-6 <https://www.itu.int/rec/R-REC-M.1371-6-202602-I/en>`_ (AIS)
     - Position reports, access and selected application messages.
     - :doc:`../users-guide/ch-ais` and :doc:`../users-guide/ais-access`.
     - A selected message and its access model do not establish coverage of every station or message type.
   * - `ITU-R M.2092-2 <https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf>`_ (VDES)
     - ASM, terrestrial and satellite exchange and shared equipment.
     - :doc:`../users-guide/ch-vdes`.
     - Resource scheduling, radio abstraction and waveform conformance are separate questions.
   * - NATO ANEP-87 Edition A Version 2 (JANUS)
     - Baseline packet, acoustic timing, reservation and repeat.
     - :doc:`../users-guide/ch-janus`.
     - The baseline packet model represents timing without reconstructing the waveform.
   * - `RFC 9171 <https://www.rfc-editor.org/rfc/rfc9171>`_ (BPv7)
     - Stored bundles, contacts, expiry and convergence layers.
     - :doc:`../users-guide/ch-bundles`.
     - Check support for extensions and security providers before relying on them.

The repository's ``doc/project/evidence/protocol/`` directory contains
separate standards evidence for AIS, VDES, JANUS and BPv7. Read the
linked requirement, edition, implementation and test together. The evidence
is scoped to the recorded feature and version. If the scenario changes a
standard parameter, distinguish a permitted configuration from an assumption
introduced for the experiment. The :doc:`../researchers-guide/validation`
describes what different validation checks establish.

For a concrete scope check, the JANUS evidence at
``doc/project/evidence/protocol/janus/standards.md`` identifies ANEP-87
Edition A Version 2 and its source checksum. It states that packet version 4
and Band A timing are modeled, while the baseline packet profile does not
generate or decode the specified waveform. The same file identifies a
separate optional chat-cargo profile. A timing match alone cannot support a
waveform claim. For BPv7, ``doc/project/evidence/protocol/bpv7/standards.md``
maps the selected wire profile to individual RFC sections and describes
its restrictions. Check the relevant profile and later feature evidence
before generalizing a codec result to complete bundle-agent behavior.
