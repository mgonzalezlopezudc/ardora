# Terrestrial AIS checks

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** AIS-C-* · **Stands on:** [AIS feature map](features.md)

| Check | Feature | Stimulus and observations |
| --- | --- | --- |
| AIS-C-WIRE | AIS-F-WIRE | **Wire.** Present one byte-exact example of each supported layout and a frame with valid HDLC structure and incorrect FCS. Verify the parsed fields and lengths, transmitted octet bit ordering and suppression of the damaged frame. |
| AIS-C-AUTONOMOUS | AIS-F-AUTONOMOUS | **Autonomous.** Start a vessel after other traffic begins. Observe listen-only initialization, the entry message, recurring position reports, cadence changes and the treatment of reservations across a minute boundary. |
| AIS-C-PRIORITY | AIS-F-PRIORITY | **Broadcast order.** Submit binary and safety traffic together in both orders. At a peer, identify the safety message and each binary payload. Reverse two binary submissions to check ties. At a shore station, offer safety before an aid report. Compare an intact fixed reservation with the same slot claimed by a peer. Check active access and individual expiry separately. |
| AIS-C-SILENT | AIS-F-SILENT | **Silent mode.** Begin silent or switch a reporting vessel into silence. Deliver an addressed UTC inquiry, check reception and absence of transmissions, then resume and check for periodic reports without a delayed answer. Separately check how the model completes pending and new socket requests. |
| AIS-C-UTC | AIS-F-UTC | **UTC inquiry.** Compare both layouts with literal octets and vary their lengths. Address a vessel and then a different station on each channel. Check the reply at shore, including UTC at transmission, and require silence from Class B CS. |
| AIS-C-CARRIER-SENSE | AIS-F-CARRIER-SENSE | **Carrier sense.** Put decodable or undecodable energy into each of the candidate periods. Require a skip while every candidate is busy. Remove the energy and observe the RF start relative to the candidate period. |
| AIS-C-SHORE | AIS-F-SHORE | **Shore.** Observe a shore station's synchronization and reservation reports. Compare the reservations on each channel and the treatment of a base within and beyond 120 nautical miles. |
| AIS-C-CONTROL | AIS-F-CONTROL | **Control.** Send a valid assigned rate and then a regional tuning command. Compare the recipient's transmitted report type, cadence and VHF channel with the applicable command. |
| AIS-C-SYNC | AIS-F-AUTONOMOUS | **Synchronization sources.** Advertise UTC and base-derived timing with distinguishable arrival phases. Observe two-report qualification, source priority, loss of qualification, and acquisition of a replacement source. |
| AIS-C-REUSE | AIS-F-AUTONOMOUS | **Intentional mobile reuse.** Advertise local allocations on both physical channels. Exercise free slots, all five reuse priorities, range ordering at equal priority, and exclusion of a source after reuse. |
| AIS-C-GROUP | AIS-F-CONTROL | **Group selectors.** Send a group assignment to mixed terrestrial profiles and ship types straddling a geographic region. Observe assignment indications and channel use after successful command reception. |
| AIS-C-TIMERS | AIS-F-CONTROL | **Assignment and quiet timers.** Compare first assigned and first subsequent autonomous reports under a rate assignment. Send a second quiet command during an active quiet period and verify the deadline through resumed reporting. |
| AIS-C-ADDRESSED | AIS-F-SERVICE | Exercise Messages 6 and 12 with matching, incorrect or absent acknowledgments. Check the recipient, sequence, channel, retry flag, delay and final service result. For a Class B CS recipient of Message 12, jam successive access windows and observe Message 13 on the receiving channel or exhaustion. |
| AIS-C-POLL | AIS-F-SERVICE | Interrogate two Class B profiles on each channel. Compare other destinations, scheduled offsets, autonomous responses and a busy channel. |
