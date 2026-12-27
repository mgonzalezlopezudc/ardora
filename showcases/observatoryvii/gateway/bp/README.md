# Acoustic observation with BP fragments and reports

This scenario sends one original observation over the acoustic radio to the
buoy at 63 s and admits it to BP at 64 s. The buoy holds it for a UDP bundle
contact at 68 s. Run all five configurations with the prebuilt release:

```sh
source ./setenv
showcases/observatoryvii/gateway/bp/run.sh /tmp/observatory-vii-bp
```

In `AcousticFragments`, the agent fragments the 33-byte observation data unit
into payloads of at most 10 bytes. It stores and submits four fragments; the
shore agent reassembles them and the application receives the exact original
record. `AcousticFragmentsExpired` moves the contact to 115 s, beyond the
record's 113 s deadline: all four stored fragments expire and none are sent.

In `AcousticReport`, fragmentation is disabled. The destination generates a
BP delivery report, sends it on a reverse UDP contact at 70 s, and the buoy
receives it and retires its matching stored bundle. `AcousticReportExpired`
opens the forward contact after expiry and produces no delivery or report.
`AcousticReportDisabled` delivers the observation with reporting and retirement
disabled, and the reverse CLA sends no report. The two arms are separate
because `retireDeliveredBundles` rejects source fragmentation in the native
agent. Local admission and UDP submission are not final delivery.

The checker compares the original record bytes, source and sequence at
acoustic generation, buoy admission, BP handoff and shore receipt. It checks
fragment submission, reassembly and report-generation, receipt and retirement
counters. It does not independently decode fragment extents or the report
subject on the wire; the agent performs report matching. The contacts are
configured research inputs on a wired UDP/IP link, not measured outages. See
the [audit](../../../../audit/ocean/vii/gateway/bp/README.md) for evidence and
remaining limits.
