# ITU-R M.1371-6 terrestrial AIS statements

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** M13716-* · **Stands on:** [AIS standards family](../../protocol/ais/standards.md)

| ID | Source | Checkable statement |
| --- | --- | --- |
| M13716-PAYLOAD | Annex 7 Tables 46–50, 65, 68, 70, 73–74 and 76–78 | Position reports, static data and shore commands carry fields and lengths defined by their format. |
| M13716-WIRE | A2-3.2.2, A2-3.3.7 and A6-4.3.2 | The data goes on the wire least-significant bit first within each octet, with HDLC FCS, stuffing and NRZI. One long packet has a single framing envelope. |
| M13716-ENTRY | A2-3.3.3 and A2-3.3.5.2 | An Annex 2 vessel listens for one minute before selecting an entry slot. |
| M13716-SYNC | A2-3.1.1 and A2-3.1.3 | Eligible sources determine slot phase, frame alignment and the transmitted synchronization state. |
| M13716-GARBLED | A2-3.1.6 and A6-4.3.1.3 | Classify a slot as garbled when no message is decodable and received power exceeds background noise by more than 16 dB. Only a repeater distinguishes it from a free slot for access. |
| M13716-ACCESS | A2-3.3.1–7 and A2-4.4.1 | Allocations apply to the transmission channel. Increment and timeout fields describe later slots, and intentional reuse respects the eligibility rules. |
| M13716-PRIORITY | A2-3.3.4.2.1, Table 14, A2-4.2.3 and Annex 7 Table 44 | Serve waiting broadcasts by priority, retaining submission order for ties. Message 21 has priority 1, Message 14 priority 2 and Message 8 priority 4. Lower numbers take precedence. |
| M13716-SILENT | A2-3.3.2.4 | A silent station continues to receive VHF data link messages while suppressing all transmissions. |
| M13716-UTC | A7-3.2, A7-3.8, A7-3.9, Tables 42, 49 and 58 | Request UTC and date with a 72-bit Message 10 addressed to the intended station. A responding mobile sends a 168-bit Message 11 with time and position only in response to that inquiry and on its channel. Class B CS does not send Message 11. |
| M13716-RATE | Annex 1 Tables 1–2 and A2-4.3.1 | Reporting intervals depend on station class, motion, navigation status and, for Class B SO, congestion. |
| M13716-STATIC | A1-4 and A7-3.22 | Class A static and voyage data use Message 5. Class B static data use a pair of Message 24 parts. |
| M13716-CS | A6-4.3.1–3 | Class B CS tests available periods for energy using a rolling per-channel baseline and transmits at the 20-bit offset when a candidate is free. |
| M13716-SHORE | A2-3.1.3.3.1 and A7-3.18 | A shore station advertises its fixed blocks. The allocation describes an offset, length, repeat interval and lifetime. |
| M13716-CONTROL | A2-3.3.6, A2-4.1 and A7-3.14, 3.20–21 | Applicable shore commands can assign reporting schedules and regional channel settings. |
| M13716-ADDRESSED | A2-5.3.1, A6-4.3.3.2 and A7-3.4–5, 3.10–11 | Addressed binary and safety traffic uses a sequence number and a matching acknowledgment. Check retransmission, timeout and the Class B SO exception. |
| M13716-POLL | A2-3.3.2.3, A6-4.3.3.3.3 and A7-3.13 | A station answers an applicable interrogation on the incoming channel, subject to access and timing rules. |
