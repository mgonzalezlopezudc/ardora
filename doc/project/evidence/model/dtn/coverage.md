# DTN research model coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 wire profile](../../protocol/bpv7/standards.md)

See the [current campaign](campaign.md) for the applicable decision groups,
agent observations and verification limits.

## Standalone fixture map

Follow the [features](../../protocol/bpv7/features.md) to their source statements and the [checks](../../protocol/bpv7/checks.md) to the expected observations. The rows identify selected cases by zero-based run number. Each is a source review with no new execution verdict. An open row needs further evidence.

| Feature | Check | Fixture | Runs | Evidence boundary |
| --- | --- | --- | --- | --- |
| BP-F-WIRE | BP-C-WIRE | [BundleOriginOptions](../../../../../tests/protocol/dtn/BundleOriginOptions.test) | 0–4 | Compare X-25 primary and payload bytes with independent vectors for whole bundles at handoff. |
| BP-F-WIRE | BP-C-WIRE | [BundleFlagAdmission](../../../../../tests/protocol/dtn/BundleFlagAdmission.test) | 0 | Check each unknown primary and payload bit and compare the outgoing bytes. Contrast structural rejection with unsupported application acknowledgement. |
| BP-F-WIRE | BP-C-WIRE | [BundleProtectedCrc](../../../../../tests/protocol/dtn/BundleProtectedCrc.test) | 0–6 | Compare primary integrity coverage, payload-only coverage, missing protection and corrupted input. |
| BP-F-WIRE | BP-C-WIRE | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 0–1 | Wire rejection and byte preservation. |
| BP-F-WIRE | BP-C-WIRE | [BundleFragmentSecurityOrder](../../../../../tests/protocol/dtn/BundleFragmentSecurityOrder.test) | 0 | Check identical retained BIBs, ten-field primaries and the codec refusal. Compare the original whole and fragmentary verification inputs independently. |
| BP-F-WIRE | BP-C-WIRE | [BundleFragmentPrimary](../../../../../tests/protocol/dtn/BundleFragmentPrimary.test) | 0 | Compare four literal fragment encodings, field counts, offset bounds and CRC-free structural disposition. |
| BP-F-WIRE | BP-C-WIRE | [BundleDeterministicCbor](../../../../../tests/protocol/dtn/BundleDeterministicCbor.test) | 0 | Check preferred widths across block and status fields, fixed security outputs and retained opaque bytes. Separate supported and refused container forms. |
| BP-F-WIRE | BP-C-WIRE | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) | 0 | Verify primary fields, fragment extents, optional payload CRC omission, checksums and Bundle Age boundaries. |
| BP-F-WIRE | BP-C-WIRE | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 21–51 | Malformed primary and canonical blocks, CRC and extension handling, relay updates and hop-count boundaries. |
| BP-F-IPN | BP-C-IPN | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 4 | Equivalent endpoint encodings. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleOriginOptions](../../../../../tests/protocol/dtn/BundleOriginOptions.test) | 0–4 | Compare creation time, sequence, age and hop count at three agents through expiry. Reject limits 0 and 256 before admission. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleCreationLifetime](../../../../../tests/protocol/dtn/BundleCreationLifetime.test) | 0 | Verify request timestamps, counter reset, residence override and retained copies through expiry at three agents. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 5–10 | Nonzero age across two departures, hop limits and encoded size. Lifetime equality remains separate. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleLocalClock](../../../../../tests/protocol/dtn/BundleLocalClock.test) | 0–1 | Compare admission, age at handoff, first expired millisecond and deferred delivery with both local clocks. Check creation pairs after expiry. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleRegistrationPolicy](../../../../../tests/protocol/dtn/BundleRegistrationPolicy.test) | 0–1 | Compare two failure actions while passive or disconnected. Verify receipt order, incomplete carriers, duplicate suppression and expiry. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleAdapterChoice](../../../../../tests/protocol/dtn/BundleAdapterChoice.test) | 0–8 | Compare a single next hop over UDP and TCPCL with each path eligible alone or neither eligible. Inspect retention and expiry. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleAgent_1](../../../../../tests/module/BundleAgent_1.test) | 0–4 | Local registration availability and deferred delivery. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleTcpHopCount](../../../../../tests/protocol/dtn/BundleTcpHopCount.test) | 0–3 | Bundle Age and Hop Count at outgoing transport. |
| BP-F-FRAGMENTS | BP-C-FRAGMENTS | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) | 0 | Check the fragment indicator against whole and fragment primary arrays, including a final byte exactly at the ADU boundary. |
| BP-F-FRAGMENTS | BP-C-FRAGMENTS | [BundleReassembly](../../../../../tests/protocol/dtn/BundleReassembly.test) | 0–29 | Check conflicts, refusal, CRC failures, duplicates and exact gap recovery. Vary entry and byte limits before and after the lifetime of an incomplete or delivered bundle. |
| BP-F-FRAGMENTS | BP-C-FRAGMENTS | [BundleReassembly](../../../../../tests/protocol/dtn/BundleReassembly.test) | 30–39 | Verify agreeing private blocks, exact memory budgets, block refusal, removal or deletion, first-arrival overlap, expiry and delayed registration. |
| BP-F-FRAGMENTS | BP-C-FRAGMENTS | [BundleReassembly](../../../../../tests/protocol/dtn/BundleReassembly.test) | 40–41 | Check the complete payload by original carrier extent, reject other identities and compare holds and retained bytes on both sides of expiry and delivery. |
| BP-F-FRAGMENTS | BP-C-FRAGMENTS | [BundlePrivateFragmentRelay](../../../../../tests/protocol/dtn/BundlePrivateFragmentRelay.test) | 0–5 | Check exact private-block placement on two UDP hops, one destination delivery, whole and fragment splitting, atomic byte-cap refusal, and conflict with a retained whole bundle. |
| BP-F-REPORT | BP-C-REPORT | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) | 0 | Compare single and combined status records, report times, reasons 8 and 11, fragment extents and malformed inputs. |
| BP-F-REPORT | BP-C-REPORT | [BundleDeliveryReport](../../../../../tests/protocol/dtn/BundleDeliveryReport.test) | 0–22 | Local and UDP reports, including paired reception and delivery requests with and without timestamps. |
| BP-F-REPORT | BP-C-REPORT | [BundleCancellation](../../../../../tests/protocol/dtn/BundleCancellation.test) | 0–3 | Cancel before contact and after size refusal. Check the producer, pending hold, UDP submission, optional reason 3 report and refusal before queue export. |
| BP-F-REPORT | BP-C-REPORT | [BundleReportDefaults](../../../../../tests/protocol/dtn/BundleReportDefaults.test) | 0–5 | Compare disabled reporting, two to four reserved return opportunities, and a fourth requested report. Check generated counts, paced submissions and actual receipt at the UDP peer. Measure the return PPP byte totals after encapsulation. |
| BP-F-REPORT | BP-C-REPORT | [BundleAdapterChoice](../../../../../tests/protocol/dtn/BundleAdapterChoice.test) | 0–8 | Read the timed reason-zero forwarding report on the reserved return path after final refusal or acknowledgement. Vary policy, request and refusal reason. |
| BP-F-REPORT | BP-C-REPORT | [BundleTcpReconnect](../../../../../tests/protocol/dtn/BundleTcpReconnect.test) | 0–7 | Forwarding report after a TCPCL ACK, suppressed under defaults or on connection refusal. |
| BP-F-REPORT | BP-C-REPORT | [BundleHopLimitReport](../../../../../tests/protocol/dtn/BundleHopLimitReport.test) | 0–38 | Match reason 8, 9 and 11 reports on UDP. Check one combined reception and deletion record with both switches enabled and either disabled. |
| BP-F-REPORT | BP-C-REPORT | [BundleNoTimelyContactReport](../../../../../tests/protocol/dtn/BundleNoTimelyContactReport.test) | 0–13 | Compare the stored deadline and forwarding record before expiry with deletion, independent sequence expiry and restart controls. |
| BP-F-REPORT | BP-C-REPORT | [BundleTrafficPared](../../../../../tests/protocol/dtn/BundleTrafficPared.test) | 0–18 | Track forwarding records and scheduled copies by identity through expiry. Compare local reassembly with forwarding two overlapping fragments over long and short contacts. |
| BP-F-REGISTRY | BP-C-REGISTRY | [BundleAdministrativeRegistry](../../../../../tests/protocol/dtn/BundleAdministrativeRegistry.test) | 0–1 | Check relay bytes and scheduled route metadata, then distinguish envelope acceptance, report actions, duplicate replay and CRC refusal. |
| BP-F-TCP | BP-C-TCP | [Tcpclv4Stream](../../../../../tests/protocol/dtn/Tcpclv4Stream.test) | 0–1 | Fixed vectors and TCP read modes. |
| BP-F-TCP | BP-C-TCP | [BundleTcpPartialWrite](../../../../../tests/protocol/dtn/BundleTcpPartialWrite.test) | 0–15 | Interrupt local submission at a known byte, verify the remaining stream and TCP close, and check keepalive policy, omitted node ID and transfer ID exhaustion. |
| BP-F-TCP | BP-C-TCP | [BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) | 0–49 | Compare acknowledgement flags, IDs and byte counts, unknown acknowledgement rejection, session extension criticality and duplicate Transfer Length refusal. Check both negotiated receive limits, keepalive spacing, idle timeout, refusals before and after the first segment completes and FIN on missing headers in both roles. Verify storage refusal before a final ACK and refusal during session termination. |
| BP-F-TCP | BP-C-TCP | [BundleTcpReconnect](../../../../../tests/protocol/dtn/BundleTcpReconnect.test) | 0–7 | Default single attempt, bounded retries, capped backoff and recovery. |
| BP-F-TCP | BP-C-TCP | [BundleTcpKeepaliveBoundary](../../../../../tests/protocol/dtn/BundleTcpKeepaliveBoundary.test) | 0–2 | A peer keepalive one nanosecond before the deadline or at the deadline with input priority resets the inactivity timer. One nanosecond later it cannot prevent Idle timeout. |
| BP-F-BPSEC | BP-C-BPSEC | Open | — | [Context qualification](../../protocol/bpv7/bpsec-context-qualification.md) covers external vectors. Dynamic target selection and security across fragmentation remain open beyond the [fixed whole-bundle profiles](origination.md). |
| BP-F-BPSEC | BP-C-BPSEC | [BundleFragmentSecurityOrder](../../../../../tests/protocol/dtn/BundleFragmentSecurityOrder.test) | 0 | Check identical retained BIBs, ten-field primaries and the codec refusal. Compare the original whole and fragmentary verification inputs independently. |
| BP-F-BPSEC | BP-C-BPSEC | [BundleFragmentPrimary](../../../../../tests/protocol/dtn/BundleFragmentPrimary.test) | 0 | Compare whole and fragmented input at the security adapter boundary, including a retained integrity block. |
| BP-F-BPSEC | BP-C-BPSEC | [BundleProtectedCrc](../../../../../tests/protocol/dtn/BundleProtectedCrc.test) | 0–10 | Verify mixed CRC-32C and CRC-16 delivery and check admission and refusal counts for invalid field counts and unprotected payloads. |
| BP-F-TCP | BP-C-TCP | [TcpclMandatoryWireFlags](../../../../../tests/protocol/dtn/TcpclMandatoryWireFlags.test) | 0–3 | Compare the literal Transfer Length item and delivery with no declared length. Toggle reserved session, segment, acknowledgment and termination flags and check their effect on delivery and replies. |
| BP-F-IPN | BP-C-IPN | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) | 0 | Exact code-2 output for default and nondefault allocators, unpacked unsigned integer widths through the maximum service value, and equivalent packed receive vectors. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleEncoding_1](../../../../../tests/unit/BundleEncoding_1.test) | 0 | Independently checksummed Previous Node, Age and Hop Count vectors yield typed metadata. Duplicate Previous Node and Hop Count fail with distinct block numbers. Receive limit 1 and 255 pass and 0 and 256 fail. The fixture does not exercise choosing a limit at origination. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 6–10 | Run 6 forwards two copies with an exact two-item unsigned array, preserving limit 24 and increasing count from 23 to 24 across a CBOR integer-width transition. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 14–20 | Static UDP forwarding compares exact wire bytes with all three blocks, substitutes the relay dtn node ID for received ipn:23.0, and removes that block when attachment is disabled. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleContacts](../../../../../tests/protocol/dtn/BundleContacts.test) | 0 | The originator enables Previous Node attachment and submits the same bytes as a source bundle without that extension. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleHopLimitReport](../../../../../tests/protocol/dtn/BundleHopLimitReport.test) | 0–38 | Case 1 delivers once to the registered relay destination at hop-limit equality, versus refusal to forward beyond that limit in case 5. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleContacts](../../../../../tests/protocol/dtn/BundleContacts.test) | 0–13 | Static UDP origin and relay submit at the selected contacts and the addressed destination receives once in case 0. Case 6 withholds the origin contact. Configured UDP routes distinguish peer and contact choice in case 7. Dynamic selection between suitable adapters is untested. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleNoTimelyContactReport](../../../../../tests/protocol/dtn/BundleNoTimelyContactReport.test) | 0–13 | A nonmember with no timely contact or no route releases the subject and reports reason 7 or 6. A pre-expiry contact and temporary submission failures distinguish forwarding and retention from deletion. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleTcpResidenceExpiry](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test) | 0–7 | In case 0 Forward pending survives segmentation and clears after the final acknowledgement while the underlying record remains. A terminal no-retry failure is untested for this constraint. |
| BP-F-REPORT | BP-C-REPORT | [BundleTcpResidenceExpiry](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test) | 0–7 | Expiry clears the forwarding and segmentation constraints together with the affected record, and preserves a separate fragment. No general assertion covers every retention class. |
| BP-F-CLA | BP-C-CLA | [BundleTcpPreviousNode](../../../../../tests/protocol/dtn/BundleTcpPreviousNode.test) | 0–1 | An actual receiving TCPCLv4 adapter negotiates cleartext sessions, accepts a transfer and distinguishes duplicate and conflicting replays. The fixture does not cover all mandatory TCPCL capability. |
| BP-F-CLA | BP-C-CLA | [BundleDeliveryReport](../../../../../tests/protocol/dtn/BundleDeliveryReport.test) | 0–22 | UDP reverse-contact reports depart exactly 100 ms apart with the configured pacing in cases 20–21 and exactly 1 s apart in case 22. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleTrafficPared](../../../../../tests/protocol/dtn/BundleTrafficPared.test) | 0–18 | Runs 9–14 vary Bundle Age independently with zero creation time, reaching exact lifetime and one millisecond on either side. Expiry and reporting follow the supplied age. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleFormat](../../../../../tests/protocol/dtn/BundleFormat.test) | 21–51 | Cases 34–36 compare zero creation time with zero, two and one age blocks. Only the single-block case forwards and delivers. The codec separately refuses a duplicate age with nonzero creation time. No zero-time local origin wire output is observed. |
| BP-F-TCP | BP-C-TCP | [BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) | 0–52 | Runs 24 and 51 set all seven reserved contact bits with CAN_TLS clear in the passive and active production roles, respectively. Both complete valid session and transfer exchanges. |
| BP-F-TCP | BP-C-TCP | [verify_tcpcl_tls_peer](verify_tcpcl_tls_peer.py) | 0–116 | Both roles check certificate version, path, role purpose, session identity and negotiated TLS parameters. Active restarts vary credentials and the negotiated segment limit. Run 82 uses paced writes. Both roles also force two suites, reject TLS 1.2-only peers and compare directory constraints, explicit issuer policy, chain revocation and RSA signatures. |
| BP-F-TCP | BP-C-TCP | [verify_tcpcl_tls](verify_tcpcl_tls.py) | 0–7 | Paired agents exercise mutual TLS, trust, extended key usage, cleartext policy and session identity. |
| BP-F-BPSEC | BP-C-BPSEC | [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) | 0–5 | Production egress matches independent exact bundles with targets [1] for payload BIB and BCB and [0,1] for primary-and-payload BIB. The lists are nonempty, use distinct numbers, and point to existing blocks. This profile fixes the target lists and does not expose extension target selectors. |
| BP-F-BPSEC | BP-C-BPSEC | [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) | 0–3 | The emitted BIB has number 2, targets only the payload or primary and payload, and carries independent HMAC-SHA-384 results. The fixed-target producer does not compose BIBs with pre-existing security blocks. |
| BP-F-BPSEC | BP-C-BPSEC | [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) | 4–5 | The emitted BCB targets payload block 1 and has the replication-in-every-fragment flag set in the canonical block header. The producer emits a whole bundle with fragmentation prohibited. |
| BP-F-WIRE | BP-C-WIRE | [BundleSecurityOrigination](../../../../../tests/protocol/dtn/BundleSecurityOrigination.test) | 0–5 | Independent emitted whole-bundle vectors compare CRC fields for types zero and two. The CRC-less primary appears only with a BIB targeting that block. The BCB output retains the primary CRC-32C and omits the checksum for the encrypted payload with CRC type zero. |
| BP-F-WIRE | BP-C-WIRE | [BundleAdminPolicy](../../../../../tests/protocol/dtn/BundleAdminPolicy.test) | 0–3 | Deliver both administrative IPN wire forms to two agents. Compare duplicate allocations and canonical aliases with distinct allocators and nodes. |
| BP-F-WIRE | BP-C-WIRE | [BundleIpnEndpointMatching](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test) | 0 | A configured three-node IPN deployment delivers both wire representations of each administrative EID exclusively at its addressed node, with the other nodes retaining it for forwarding. Uniqueness is established for the configured identifiers. Duplicate configuration detection is outside the observation. |
| BP-F-IPN | BP-C-IPN | [BundleIpnEndpointMatching](../../../../../tests/protocol/dtn/BundleIpnEndpointMatching.test) | 0 | Packed and separate IPN wire fields match the addressed administrative element and application registration. Allocator-only and node-only destination changes reach different administrative elements. A service-only change is refused at that node. The exact remote wire survives preparation for forwarding. |
| BP-F-TCP | BP-C-TCP | [BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) | 0–55 | Run 53 resets TCP with two incomplete transfers. The BPA emits one transmission failure for ID 0 and one reception failure for ID 7. Runs 54 and 55 cover a crossed START and a truncated segment. Run 51 completes without either signal. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleLifecycle](../../../../../tests/protocol/dtn/BundleLifecycle.test) | 0–2 | Three concurrent named requests acquire Dispatch pending before forwarding or local delivery. Run 1 checks both fragment extents of the first request separately. |
| BP-F-WIRE | BP-C-WIRE | [BundleLifecycle](../../../../../tests/protocol/dtn/BundleLifecycle.test) | 0–2 | Inspect the pending receive procedure before decoding. Compare a truncated primary with the stored control, then test identified reception and rejection of a damaged payload. |
| BP-F-WIRE | BP-C-WIRE | [BundleDeliveryReport](../../../../../tests/protocol/dtn/BundleDeliveryReport.test) | 0–22 | The DTN empty-demultiplexer and IPN service-zero profiles emit distinct literal administrative bundles, use the configured node IDs as their source and report destination, and deliver the decoded report at the addressed node. |
| BP-F-FORWARD | BP-C-FORWARD | [BundleTcpSession](../../../../../tests/protocol/dtn/BundleTcpSession.test) | 0–55 | Runs 53 and 55 end the only TCP attempt without acknowledgement or retry. Run 54 completes it. The retained subject has neither Forward pending nor a pending segment hold at finish. BundleTcpResidenceExpiry run 0 checks the transition at final acknowledgement. |

## INET snapshot of 2026-12-11

At implementation parent `1c42ceef0f`, the U9-C1 codec passed the native `BundleEncoding_1.test` using OMNeT++ `opp_test` in an isolated work directory and a shared test library compiled with the new codec and the existing INET release library. The test covers serialization, parse dispositions, raw flags and ADU offsets. The BPA, store, convergence layer and peer delivery have separate verification requirements.

The codec takes typed primary fields and produces a contiguous wire value. On decode the returned payload offset and length refer to the caller’s original bytes. This keeps CRC and block ownership local to the codec. The forwarding path can retain the original bundle to preserve unrecognized bits. INET packet chunk representation will be evaluated with its first transport caller.

The byte count is available before serialization. The encoder and decoder bound the wire size to 65,507 bytes and the decoder also accepts a tighter caller-supplied limit. The current reader has fixed nesting depth and uses the finite wire input to limit the number of canonical block numbers it tracks. The bundle-size bound describes serialized bytes.

The wire probe used this sequence with OMNeT++ and the repository libraries on the executable and library paths.

```sh
repo="$PWD"
probe="$(mktemp -d)"
mkdir "$probe/work"
opp_test gen -w "$probe/work" "$repo/tests/unit/BundleEncoding_1.test"
clang++ -std=c++17 -Wall -Wextra -Werror -fPIC -shared \
    -I "$repo/src" -I /home/miguel/omnetpp/include \
    "$probe/work/BundleEncoding_1/test.cc" \
    "$repo/src/inet/applications/dtn/BundleEncoding.cc" \
    -L "$repo/src" -lINET -L /home/miguel/omnetpp/lib -loppsim -loppcommon \
    -o "$probe/libinet_u9_test.so"
opp_test run -w "$probe/work" -p /home/miguel/omnetpp/bin/opp_run \
    -a -u Cmdenv -l "$probe/libinet_u9_test.so" -- "$repo/tests/unit/BundleEncoding_1.test"
```

The codec test passed.

## UDP path qualification

A temporary two-host StandardHost fixture sent codec bytes through a real `UdpSocket` and PPP interface. The socket bound to port 9010 and sent to port 9020 using IPv4. Both packets set `FragmentationReq.dontFragment`. The two PPP interfaces had IP MTU 87 B, bitrate 1 Mbit/s and propagation delay 1 ms. The 59 B bundle formed an 87 B datagram. The PPP model added 5 B of header and 2 B of trailer, making the predicted delay 1 ms + 94 × 8 µs = 1.752 ms. The sole UDP delivery arrived at 1.001752 s for a 1 s departure. The receiver checked `L3AddressInd`, `L4PortInd` and exact bundle bytes. IPv4 rejected the other datagram at 88 B and generated the logged ICMP Packet Too Big indication with MTU 87 B. C3 still needs the CLA handoff, peer configuration and contact scheduling tests.

The fixture, source, INI and full event log are retained in `/tmp/inet-u9-wire.z97WTS/udp/`.

## Bounded volatile store

The store keeps one entry per bundle identity. Releasing wire bytes leaves the identity reserved until expiry. Admission expires old entries before checking either capacity. Each entry expires at creation plus lifetime plus one DTN millisecond. Only retained wire bytes contribute to the byte count.

The native `BundleStore_1.test` passed against both existing debug and release libraries in isolated harnesses. It covers exact and independently exhausted capacities, conflict versus duplicate, tombstone-only duplicate, and admission at 3000 ms and 3001 ms before a separate expiry callback. Debug artifacts are in `/tmp/inet-bundle-store.fPgf5x/BundleStore_1`. The agent adds pre-serialization capacity checks using the same store limits.

## Local bundle agent

The local agent uses typed requests and replies over zero-delay fixture gates. Producer IDs and configured service endpoints map to gate indices. Active consumers register on the service gate. A local acceptance returns the assigned identity and then emits the owned ADU message to an active consumer, or retains the bundle for later registration. The agent tracks only destinations and identities for pending local deliveries. The store owns the wire records. After delivery the store releases the wire and retains its tombstone.

The native release `BundleAgent_1.test` passed with a separate shared test library containing the agent, generated control messages, store and codec. The test exercises two producers at the same tick, duplicate registration, unknown service, producer gate mismatch, capacity refusal, retained conflict, tombstone-only duplicate, expiry before admission at the same tick, stop/start and crash/start at a shared creation time. The expiry timer uses a later scheduling priority than ordinary input, with an explicit sweep before admission. The resulting conservation is six accepted = four delivered + one expired + one discarded at stop. The test also observed six refusals, two duplicates, one conflict, one remaining tombstone and zero retained records.

Release artifacts are in `/tmp/inet-u9-wire.z97WTS/work/BundleAgent_1`. The integrated debug rerun passed, with artifacts in `/tmp/inet-u9-debug.8TCkTb/BundleAgent_1`. Running the release fixture with `--simtime-resolution=10ms` failed at agent initialization with the expected one-millisecond representability diagnostic. `BundleEncoding_1.test` and `BundleStore_1.test` passed in the corresponding isolated harnesses. This fixture exercises local handoff and lifecycle. The transport probe above qualifies the UDP path separately for C3.

## Configured contacts and replication

The local UDP convergence layer combines configured peer tuples, explicit path MTUs, half-open contact windows and a shared pacing timer. Static next hops are the default. The opt-in blind replication policy replaces that filter with all eligible peers. The BPA owns the retained wire and provides bounded forwarding metadata. The CLA sends a copy through its bound socket and records the local disposition. No peer acknowledgement enters these decisions.

The native release harness passed `BundleContacts.test` (eight cases), `BundleFormat.test` (four cases), `BundleBlindReplication.test` (three cases) and the repeated `BundleAgent_1.test`. The real wire paths use IPv4 over PPP. The tests verify 5 s and 25 s submission, the independent 1.752 ms hop delay, local size refusal and downstream DF rejection, received-after-close acceptance, adjacent windows, shared pacing, peer guards, CRC and malformed wire refusal, and unrecognized bit preservation. The diamond fixture records exact wire bytes and timestamps for five normal submissions, six with the reverse window and four with the full relay. It verifies one destination handoff in each run. A separate configuration with overlapping windows for one peer failed at CLA initialization with the expected diagnostic.

Native logs and scalars are in `/tmp/inet-u9-wire.z97WTS/work/`. The standalone overlap diagnostic is `/tmp/inet-u9-wire.z97WTS/overlap.log`. [Contacts](../../../../../tests/protocol/dtn/bundle-contacts.md) · [Wire format](../../../../../tests/protocol/dtn/bundle-format.md) · [Replication](../../../../../tests/protocol/dtn/bundle-blind-replication.md).

## Standalone collection showcase

The `Delivered` and `Expired` showcase configurations both ran with the isolated release library and the wired showcase NED path. The analyzer reconciled one generated and accepted identity with one delivery at 25.001752 s in the positive run. The defined age interval spans 4.998248 s of the 30 s run, with mean age 26.500876 s and area 132.457950465248 s². The expiry run recorded 59 bundle bytes expired at the sender and relay, no second submission, no destination delivery and zero age coverage. The logs and scalars are in `/tmp/inet-u9-wire.z97WTS/showcase/`. [Showcase and analyzer](../../../../../showcases/dtncollection/README.md).

## Investigations

The copy-credit analysis identifies the two indistinguishable loss histories and tests conservation for a four-credit fixture. The standards investigation identifies proposed TCPCLv4 and BPA work, including exact contact and session-init bytes and split/coalesced stimuli. The investigations define gates for future implementations. [Copy-credit ambiguity](spray-and-wait-investigation.md) · [Future standards acceptance](../../protocol/bpv7/future-acceptance.md).

## Static contact plans

[Scheduled forwarding](../../../../../tests/protocol/dtn/bundle-scheduled-routing.md)
checks the UDP path, wire and contact accounting, including local capacity
and incompatible TCPCL configuration. Predicted service does not alter PPP
serialization. A plan without a timely path leaves the record for expiry.

[Retention controls](../../../../../tests/protocol/dtn/bundle-scheduled-retention.md)
cover return-path suppression after a missed forecast, CLA rebind, local
report generation and the separate return contact needed for receipt.

The [collection comparison](../../../../../showcases/dtncollection/README.md)
uses matched contact times for static, blind, credit-based and scheduled
routing. Its late-contact controls distinguish first-hop cost from delivery.
