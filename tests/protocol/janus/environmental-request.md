# Check the environmental request at the peer

Run `MODE=release tests/run-test tests/protocol/janus/JanusEnvironmentalRequest.test`
and repeat with `MODE=debug`. The [six runs](JanusEnvironmentalRequest.test)
use the [008-50 interpretation](../../../doc/project/evidence/protocol/janus/standards.md)
and [independent vectors](../../../doc/project/evidence/protocol/janus/checks.md).

Check the baseline bytes before interpreting the station selection at 3.4 s.
Runs 0–2 request BATHY, VELO and both. Runs 3–4 add unsupported AIS
or WMO1 with a valid CRC. Distinguish their flags to detect an omitted
bit 26. Run 5 supplies a bad CRC. Check radio completion before expecting
no application delivery. Request decoding establishes no response format.
