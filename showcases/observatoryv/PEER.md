# Independent replay peer

This test translates the existing native Observatory IV packet archive into a strict line protocol and invokes the C++ `Service.finish()` endpoint. The Python and C++ programs are separate implementations. The IV input is `audit/ocean/iv/window/sites.csv`: Python checks the big-endian source identity in each 36-byte wire record against its CSV site, then sends the site, vehicle, offered time and collected time. The endpoint maps the one-based site to the V zero-based sensor, queues a report, applies a successful outcome with the observed contact delay, and returns the application receipt identity and measured service latency. The peer checks all 512 identities and delays. This is a replay of an IV contact, not a reconstruction of its acoustic packet trace or a replay of its shore delivery time. A forced two-collector success verifies two energy debits and one receipt.

The tracked external BELLHOP relay playback `tests/module/data/acoustic-generated/relay/playback/links.csv` is a separate isolated propagation check: its 18 directional paths retain source, destination, sample epoch, frequency and delay. The peer verifies each returned arrival as epoch plus delay. These BELLHOP delays are not mixed with IV collection or shore delivery times, and do not pass through `Service.finish()`; they test the isolated interchange path. Neither archive is a field measurement or evidence of hardware interoperability. See [the field evidence gate](../observatoryiv/CALIBRATION.md).

Build and run from the repository root:

```sh
g++ -std=c++17 -Wall -Wextra -Werror -O2 -Isrc showcases/observatoryv/peer.cc -o /tmp/observatoryv-peer
python3 showcases/observatoryv/peer.py /tmp/observatoryv-peer
```

The executable accepts one whitespace-delimited record per line, rejects extra fields and exits nonzero on the first invalid line:

- `I site vehicle offered_s collected_s` replays one IV contact. IDs are one-based; times must be finite and ordered inside the 1200 s window. Output is `I site vehicle delay_s receipts duplicates joules`.
- `D site vehicle offered_s collected_s` performs the two-copy receipt control with a distinct second vehicle and the same output layout.
- `B tx rx epoch_s frequency_hz delay_s` replays an isolated BELLHOP arrival. IDs are `source`, `relay` or `sink`, the endpoints differ, epoch is zero, and frequency is 9440, 11520 or 13600 Hz, matching this input dataset. Output is `B tx rx epoch_s frequency_hz arrival_s`.

The peer also checks a wire/CSV identity mismatch and rejects malformed records, invalid IDs, unsupported epochs or frequencies, and invalid times. The interface validates its selected dataset's domain but does not authenticate the input or prove that a valid-looking record came from BELLHOP.
