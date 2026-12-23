# Status report defaults and TCP connection refusal

[RFC 9171 §5.1](https://www.rfc-editor.org/rfc/rfc9171#section-5.1)
requires status report generation to be disabled by default. Both fixtures
use the OMNeT++ `default` setting to select the agent's declared defaults
and repeat the stimulus with reporting explicitly enabled.

## UDP relay

[BundleReportDefaults.test](BundleReportDefaults.test) observes the three
incoming bundles and every outgoing bundle submitted by the relay. The
probe checks the incoming request flags, report-to endpoint and payload.
The default run must submit no administrative bundle. The enabled run
checks the reporter, return address, subject creation time, sequence and
assertion for each report.

| Subject sequence | Event required in both runs | Reports observed when enabled |
|---|---|---|
| 0 | Deliver byte `aa` locally | Reception and delivery |
| 1 | Forward byte `ab` to the sink | None |
| 2 | Delete because no route is known | Deletion |

The UDP forwarding request produced no report in the enabled run.
The fixture permits one for that subject. The positive forwarding
comparison uses TCPCL, where a transfer acknowledgment is observable.

## TCPCL forwarding and active opens

[BundleTcpReconnect.test](BundleTcpReconnect.test) injects the same encoded
bundle at the agent's input in all seven runs. It requests a forwarding
report to the local node. This keeps the request on the wire even when
local application submission would reject it. A 150-second lifetime keeps
the subject live through the last retry at about 125 s. Run 4 continues to
190 s to rule out another opening. The other runs end at 125 s.

| Run | TCP port 4556 | Forwarding reports | Required observation |
|---|---|---|---|
| 0 | Closed | Default | One active open and matching reset. No started session, transfer segment or report. |
| 1 | Listening | Default | One acknowledged transfer and one delivery. No report. |
| 2 | Listening | Enabled | The same transfer and delivery plus one local forwarding report for the subject after its ACK. |
| 3 | Closed | Enabled | One refused open, no segment, no ACK and no forwarding report. |
| 4 | Closed | Enabled | Eight refused opens including seven delayed retries. |
| 5 | Opens at 4 s | Enabled | Two refusals, recovery, ACK and one report. |
| 6 | Closed | Enabled | Two refusals exhaust the single retry. |

Zero reports after a refused connection describe the local policy. RFC 9171
§5.4 also considers a bundle agent's decision to end forwarding efforts.
This probe does not establish that decision from a transport reset.

The sender observes inbound TCP payloads before TCPCL processes them.
The stream framer identifies message boundaries. The test independently
constructs the expected acknowledgment for transfer 0 with START and END
set and the full submitted bundle length. It rejects a premature report,
a mismatched ACK and a second ACK. This ordering check assumes an
in-order stream without TCP retransmissions on the isolated link.

The probe observes outgoing SYNs and returning TCP responses at the
active host, matching the port pair. The first SYN starts at 2 s. Runs 0 and 3
observed no second SYN before the simulation ended. This is a regression
check for the selected profile. [RFC 9174 §4.1](https://www.rfc-editor.org/rfc/rfc9174#section-4.1)
permits another attempt, requires delay if one occurs and recommends
binary exponential backoff. Runs 4–6 measure the delay from each reset to
the next SYN. With seven retries the expected delays are 1, 2, 4, 8, 16,
32 and 60 seconds. The cap and starting delay are profile choices.
