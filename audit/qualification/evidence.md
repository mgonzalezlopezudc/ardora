# Which conclusions survive a change of test?

Start with the [requirements and evidence links](../baseline/requirements.md).
The [comparison](changes.csv) asks a different question from the
[fixture index](../baseline/inputs.csv). It compares today's inputs to
the tree that recorded the decisions, `ae4dd94f`. Earlier inventories
were assembled at several dates, so their hash differences can include
work the original reviewers had already considered.

Each row preserves the historical debug and release verdicts. The last
two columns list evidence IDs whose own bytes changed and IDs whose
current dependencies include a changed file. A fixture can appear in
both. For example, moving a byte decoder alters the include and the
dependency path. Compare the old and new decoder before inferring a
change in what a passing test establishes. The comparison follows the
headers and post-run scripts in the input register. It cannot infer all
effects of changing the simulator, topology, radio or framework.

The reassessment covers changes to the evidence chain and selected
high-risk comparisons. Independent test-side reviews used the fixtures
and underlying specifications. The VDES review also compared two
independent readings of eight modified fixtures with a separate reading
of the applicable clauses. The full regression exercises many more
fixtures than received fresh clause-by-clause review. Retain the
historical grades within their original scope. New tests do not acquire
standards credit through proximity to a requirement.

## AIS

The [course-change fixture](../../tests/protocol/ais/class-a-reporting.md)
revealed a change in behavior needed for A11. M.1371-6 A2-4.3.1.2
uses the preceding 30 seconds to detect a turn. In the 1° to 15° track
the difference still exceeds 5° at 184 s, so the increased reporting
rate must persist past 204 s. With the earlier implementation the
14.1 and 22.9 knot cases jumped from 200.613 to 204.560 s. Both builds
failed the extended check.

The one-second sensor timer and extra report planning calls both sampled
heading. Counting samples equally gave the recent heading more weight as
the station scheduled additional reports. ARDORA now treats each heading
as constant until the next sample and weights its circular components by
the elapsed time inside the window. This interpolation is a modeling
choice. The correction affects Class A and Class B SO turn detection.
The two traces now include Message 3 at 202.720 s. The slower tracks
also gain a late insertion in the last partial cycle. They retain the
existing regular-to-regular lease checks.

The [recovery boundary](../../tests/protocol/ais/M13716AisClassACourseRecovery.test)
uses a direct heading input. Before the equality correction, one sample
at exactly 5° produced the same premature return to normal as 4.99°.
The strict recovery condition now resets the continuous quiet period
at equality while leaving the test for starting a turn strictly above
5°. The 0° and 4.99° controls expect zero insertions between the regular
reports near 200 and 210 s. The 5° and 5.01° cases expect two.

An addressed transmission can complete even when both stations agree on
the wrong sequence. In [the service fixture](../../tests/protocol/ais/AisServiceFrames.test)
the sender now requests sequences 0 and 3. The radio observer decodes
the request and reply, reverses the station identities and checks the
echoed sequence and carrier. Both Messages 6 and 12 use both channels
across the cases. A receiver always returning zero would have passed
the old inputs. These cases exercise single-entry replies under
M.1371-6 A2-5.3.1 and A7-3.5 Table 54. Keep the existing A54 retry
evidence for the loss cases.

For [broadcast interruption](../../tests/protocol/ais/AisBroadcastCommitment.test),
the earlier commitment and completion checks stopped at the MAC.
The added radio observation requires one Message 14 carrying `AB`
at 130.080 s in each successful run. After interruption it requires
silence for that message through 190 s, with a later position report
to show the observer remained active.

[Entry](../../tests/protocol/ais/ClassAReportingProbe.h) and
[anchored reporting](../../tests/protocol/ais/M13716AisClassAReporting.test)
separate fields that can be assessed immediately from claims about
future transmissions. Table 19's even positive timeouts give the
current slot within the minute. The probe derives that number from
the observed start. Table 20's allocation code and keep flag can be
checked even on the last two bursts. The same-channel successor can
only be checked when it falls inside the watch. In separate release
controls, corrupting an observed even-timeout slot and flipping the
last shore-case keep bit each failed its intended comparison.

## ASM and VDE

Under M.2092-2 A3-4.5.6 an operator can designate access.
The schedule XML, end-frame interpretation and behavior at the
simulation clock limit are local choices. In the
[designated-access fixture](../../tests/protocol/vdes/M20922AsmDesignatedAccess.test)
the positive cases now check Message 2, source, application ID, payload,
carrier, bandwidth, start and duration. Moving the assignment to the
other channel and the next slot tests dependence on the schedule.
A negative run must show a submitted request. Expiry returns a rejection
while the two unrepresentable schedules leave the request pending through
75 s. A release control changing only the carrier failed the frequency
comparison. Delaying the expired request beyond the watch failed the
submission check, even though the radio remained silent.

Three encoding fixtures moved their literal vectors into the shared
hexadecimal reader. The expected ASM frame, MITDMA and terrestrial
bulletin bytes remain explicit. A boundary round trip alone would
allow matching encoder and decoder errors. The conversions to OMNeT++
test modules in network entry, random access, MITDMA tiers and terrestrial
autonomous broadcast retain the previous comparisons. Distinguish the
4,500 observed station/channel identities from the separate check on entry
transmission. The 35 deterministic random-access patterns constrain
candidate selection, without establishing a probability distribution.
A slot occupancy query cannot establish an eventual grant. The autonomous
broadcast still checks delivery to two receivers, fragmentation and the
too-long case.

The terrestrial session helper retains its per-request limit and adds
an expedited-traffic path. Tests of priority and warning handover exercise
the selected queue and outage policies. The shared-channel changes have
their own [V55 measurements](../baseline/v55.md). A configured ceiling
does not determine an unknown terrestrial receiver's interference margin.
V55 remains partial.

## Bundle forwarding and TCPCL

The old DTN reader and [shared reader](../../tests/protocol/TestBytes.h)
have the same Git blob, `61269c02`. Changing the include leaves the
literal vectors intact. In [BundleFormat](../../tests/protocol/dtn/BundleFormat.test)
case 44, the forwarding node must accept limit 255, advance count
zero to one and emit the expected bytes including CRC. RFC 9171
§4.4.3 includes 255. Rejecting that endpoint would lose the required
relay observation.

[Scheduled withdrawal](../../tests/protocol/dtn/BundleScheduledWithdrawal.test)
compares departures, received bytes and application delivery across
15 cases, including withdrawal one nanosecond before opening and exactly
at opening. RFC 9171 §§5.4 and 5.7 provide forwarding and delivery
context. The route ranking, notice cutoff and copy policy belong to
this model. An expiry counter alone cannot establish the exact deletion
time or reason under §5.5.

[The LTP contact cases](../../tests/protocol/dtn/BundleLtpContact.test)
distinguish age at the initial offer from age at forwarding under
§§4.4.2 and 5.4. The observer now checks the same bundle identity immediately
before the 13.101 s deadline and verifies removal at the deadline after
the expiry timer. It also checks the replacement at the sender after
restart and compares all bytes of the exported waiting bundle. The
queue control rejected a missing record, altered payload and trailing
data. The routing unit case checks the restored first contact, start,
finish, arrival and onward path. Contact reopening and queue export are local
lifecycle checks. RFC 9174 applies to TCPCL. For its §§4.3–4.4 the
two supplementary scripts exercise negotiated security and closure,
including an independent wire peer.

## JANUS

The [environmental request](../../tests/protocol/janus/environmental-request.md)
uses ANEP-87 Edition A Version 2 Tables XXV–XXVII. Table XXV includes
the AIS selection at bit 26, absent from the pseudo-XML on PDF page 74.
The mixed selections test the local handling of unsupported flags.
A second valid BATHY request varies all four trailing fields to expose
a constant decoder. A release control changing time code 420 to 421
failed the independent transmitted-byte comparison. A station's
selection signal establishes no response transmission.

The baseline format checks 16 flag combinations and independent CRCs
without observing the air interface. The chat case adds the peer bytes,
frequency bins and timing for one broadcast. It leaves acceptance of a
longer valid reservation for the same cargo open. The excluded coding
profiles and licensed NMEA question retain their
[original scope](../conformance-current/README.md#profile-and-source-limits).
