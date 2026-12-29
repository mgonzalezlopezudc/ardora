# BPv7 and TCPCLv4 checks

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** BP-C-* · **Stands on:** [Feature map](features.md)

A procedure tells you what to look for. Check the ledger before reporting
that a fixture actually observed it.

| Check | Feature | Stimulus and observations |
| --- | --- | --- |
| BP-C-WIRE | BP-F-WIRE | Send invalid and valid vectors through the same peer. Compare delivered bytes and check that forwarding preserves unknown flags. |
| BP-C-IPN | BP-F-IPN | Use equivalent IPN addresses encoded in different forms. Compare route selection and the original bytes at relay departure. |
| BP-C-FORWARD | BP-F-FORWARD | At 0.7 s departure after 0.201832 s receipt, check 499 ms under the fixture rounding policy. Compare arrival at the hop limit with forwarding beyond it. Check lifetime equality separately. |
| BP-C-FRAGMENTS | BP-F-FRAGMENTS | Send matching out-of-order fragments with an overlap, then isolate invalid CRCs, placement and conflicts. Close the gap and compare the delivered data unit, time and retained bytes. Check independently encoded child bytes at both UDP hops and atomic refusal when the child set exceeds the store by one byte. |
| BP-C-REPORT | BP-F-REPORT | Compare default, explicitly suppressed and enabled reports. Observe the report destination, subject identity and administrative bundle separately from application delivery. |
| BP-C-REGISTRY | BP-F-REGISTRY | Compare a supported report with an unprocessable record. Verify envelope delivery for both and no report action for the latter. |
| BP-C-TCP | BP-F-TCP | Replay the same contact, initialization, segments and close in both read modes. Verify cumulative lengths and ID. Compare a refused transfer against normal completion. Distinguish TCP connection refusal from transfer refusal and record any subsequent active opens. |
| BP-C-BPSEC | BP-F-BPSEC | Compare published context results at different scopes. Separately check target selection and security block processing in a receiving agent. |
