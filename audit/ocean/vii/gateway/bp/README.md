# Acoustic observation: BP fragmentation and delivery reports

The [new scenario](../../../../../showcases/observatoryvii/gateway/bp/README.md)
runs the native acoustic source, buoy gateway and BP agent, UDP convergence
layer, shore agent and registered observation sink. It checks the original
33-byte source 42/sequence 0 record at generation, admission, handoff and
shore. The five configurations below passed using the prebuilt release on
28 December 2026.

| Configuration | Forward submissions | Shore records | Additional BP outcome |
|---|---:|---:|---|
| AcousticFragments | 4 | 1 | Four source fragments; one reassembled delivery |
| AcousticFragmentsExpired | 0 | 0 | Four stored fragments expire before contact |
| AcousticReport | 1 | 1 | Shore generates one delivery report; buoy receives it and retires one stored bundle |
| AcousticReportExpired | 0 | 0 | Bundle expires; no report and no retirement |
| AcousticReportDisabled | 1 | 1 | No reverse submission with reporting disabled |

The forward contact opens at 68 s or, in expiry controls, 115 s. The record's
exclusive deadline is 113 s. A reverse contact opens at 70 s. These are
scenario controls. Fragment payload limit is 10 bytes, and source
fragmentation is deliberately separate from the report-retirement case:
[BundleProtocolAgent](../../../../../src/ardora/applications/dtn/BundleProtocolAgent.ned)
documents that retirement requests requiring source fragmentation are refused.
The report and retirement counters show native agent behavior; the recorder
does not independently inspect the subject identity or fragment offsets on the
wire. The [existing protocol fixture](../../../../../tests/protocol/dtn/BundleDeliveryReport.test)
separately checks report subjects and fragment extents. This integration does
not include BPSec, LTP, TCPCL, crash recovery or a physical outage; its UDP
contact uses a wired link. It makes no cross-implementation interoperability
claim.
