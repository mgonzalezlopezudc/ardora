# Reassembly after a rejected fragment

The destination has the end of the message. Give it one more input before
the prefix arrives. Can it still finish the original message? Check each
input on its own before replaying the combined sequence.

[BundleReassembly.test](BundleReassembly.test) checks whether the destination
retains a valid suffix while processing another input. Cases 6–12 isolate
one input each. The combined sequence in case 0 still checks interactions
between inputs.

The application data unit is five bytes. The suffix `CDE` arrives at
offset 2 at 1.010 s. The probe offers the test input at 1.020 s, then
the intact prefix `ABZ` at offset 0 at 1.100 s. The suffix arrived first,
so its `C` wins the overlap with `Z`. The application must receive
`ABCDE` exactly once at 1.100 s with the original endpoints and creation
time. Case 13 offers the intact prefix at 1.020 s instead and requires
delivery then.

| Case | Input at 1.020 s | Conflicts | Refusals |
|---|---|---:|---:|
| 6 | Same identity, total length 6 instead of 5 | 1 | 0 |
| 7 | Another sequence competing for the eight-byte reassembly budget | 0 | 1 |
| 8 | Two bytes at offset 4 in a five-byte unit | 0 | 1 |
| 9 | Fragment with the fragmentation prohibition set | 0 | 1 |
| 10 | Declared length 9 exceeds the eight-byte limit | 0 | 1 |
| 11 | Payload block CRC changed at byte 60 | 0 | 1 |
| 12 | Primary block CRC changed at byte 44 | 0 | 1 |
| 13 | Intact prefix, no later prefix | 0 | 0 |

Byte offsets are zero-based. The probe flips one bit in each selected
CRC and requires the decoder to return `BAD_CRC`. It also submits the
damaged bytes to the bundle protocol agent and checks the refusal and
subsequent delivery independently. These observations cover rejection
and recovery under [RFC 9171 §5.6](https://www.rfc-editor.org/rfc/rfc9171#section-5.6)
and [§5.9](https://www.rfc-editor.org/rfc/rfc9171#section-5.9). The agent's
refusal counter does not expose a deletion reason.
