# JANUS conformance

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Coverage](coverage.md), [Verification results](results.md)

ARDORA defaults to **JANUS packet version 4** and optionally sends and receives version 3 baselines under [ANEP-87 Edition A Version 2](../../protocol/janus/standards.md). The original [17 fixtures](coverage.md) passed for the logical 64-bit baseline, CRC, Annex B and C timing, Band A access and the selected gateway event. Unsupported versions are rejected before delivery or scheduling. Physical energy may still influence sensing.

The chained repeat policy, FIFO behavior and guard are model choices described in the [sender design](scheduling-design.md). The [adaptive estimator](estimator-design.md) uses synthetic inputs. Fixed sensing alone does not demonstrate background estimation.

The [verification record](results.md) describes the earlier configurations. The [extended checks](coverage.md#assertion-review) cover physical wake timing, decoder startup, continuous cargo, hopping and the five Table III presets. The detector and chip receiver are simulation models. The [offline Band A receiver study](../../../../../audit/janus/qualification.md) tests sample acquisition and reference exchange. The [optional native sample receiver](../../../../../audit/janus/qualification.md#native-simulation) reproduces the paired Band A recovery outcomes. Independent version 4 modem interoperability and field calibration remain open.

The [mandatory requirements audit](mandatory-audit.md) traces all 23 explicit obligations in the two JANUS catalogs. The [Annex interpretations](annex-interpretations.md) explain the private environmental response and three unresolved source questions.
