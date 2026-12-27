# Acoustic access and sensing review

The moving-link trial exposed a real scheduling error. The initial fit
reserved a transmit time that survived a later decision to withhold the
same sample. The fixed-peer timing, routing and detector examples still
give their expected outcomes after correcting it.

Review scope on 27 December 2026 was the untracked oceanaccess application,
showcase and OceanAccess fixture over ARDORA `a10da33c`, with INET
`d32fbda9`, clocks, IPv4 and OMNeT++ 6.5.0. Other local changes were
present. The baseline revision alone lacks these applications. Before
and after refer to the untracked implementation. See the [run commands
and numerical assumptions](../../showcases/oceanaccess/README.md).

## Findings and checks

| Trigger | Consequence before correction | Regression evidence |
|---|---|---|
| U18/U20, `Superseded`. Second offset response arrives at 11.457551215 s after motion has shifted the fit. | `TimedPeer::scheduleSlot` recorded a miss but left the previous release armed. The modem sent at 11.461182777 s. | Cancel the obsolete timer before checking the new target. Require two updates, one miss and no slot transmission. `Refresh` still sends exactly one queued sample. |
| U23, `Event` without clock exchange. | Local slot eligibility also authorized a reference timestamp. All four reports set the validity bit with no mapping. | Keep ideal local scheduling available, clear validity and send mapped zero without synchronization. Check all four payloads plus the positive `Locate` and stale `ExpiredSurvey` controls. |
| A correctly sized v1 query uses sequence zero or sets an unused bit. | The original length and type checks let it trigger a reply. Similar invalid traffic could change a reservation or neighbor table. | `OceanPeer::isValid` checks the type-specific address, sequence and word layout before dispatch. The [native fixture](../../tests/protocol/oceanaccess/OceanAccess.test) verifies one valid byte vector and silence for truncation, sequence zero and reserved data. Non-increasing fitting observations are also rejected. Other malformed types have source review only. |

## Publication and implementation boundaries

* [TSHL §§5.1–5.2](https://ant.isi.edu/~johnh/PAPERS/Syed05a.pdf)
  assumes stable propagation while estimating rate. Three beacons and
  an immediate two-way UDP exchange apply those two stages. The fourth
  complete reception is withheld from fitting. The known +20 ppm rate
  is used only in evaluation. The 20 ms asymmetry control delays reply
  stamping at the application. Neither acoustic reciprocity at sea nor
  mobile correction follows from the fixed-path check.
* [DACAP §II.A and §III](https://bpb-us-e1.wpmucdn.com/sites.northeastern.edu/dist/d/10834/files/2025/10/borja-commlet.pdf)
  supplies the no-ACK wait and warning rules. Strict warning cutoff,
  upper branch at breakpoint equality, one simulation tick over the
  interference floor, frame lengths and retry spacing are local choices.
  The checker matches modem starts, timeout, receiver release, data
  identity and completed receipt. It exercises either side of the
  warning cutoff. `LongWait` exercises the upper branch. Full backoff policy remains
  outside this evidence.
* [HydroCast §V.A](https://ic.kaist.ac.kr/publications/papers/noh2016hydrocast.pdf)
  motivates the lower-depth exit. Only the origin searches, only two
  hops are explored, and one selected relay forwards. Check directed
  discovery, escape duration, data path and sink time against geometry.
  Flooding and DBR use different frames. Counts alone cannot compare
  energy. The moving relay also shows why hearing a HELLO does not
  guarantee a link throughout the chosen lifetime.
* U23 uses an energy threshold, a synthetic modem pulse and an offline
  grid. The checker independently computes power at both radii, matches
  local triggers in the ideal-clock controls and checks mapped payloads
  for localization. `Overlap` reproduces all four traffic-only triggers.
  This detector cannot establish event identity. `EqualSteps` clamps gain through
  450 m to isolate timing with equal received amplitudes. Grid uniqueness says
  nothing about continuous-plane uniqueness.

## Reproduction

Run the showcase checker and the four-run native fixture in both build
modes. Keep the two result directories separate. Recheck with `--read`.
The six U31–U33 controls use the existing protocols to measure failure
under motion. Implementing MU-Sync, R-MAC, UWAN-MAC, VAPR and energy-aware
DBR remains open.

Release and debug each passed 45 acoustic trials and three expected
configuration rejections, plus all four native runs. The first 43 runs
per mode and the two additional `EqualSteps` and `LongWait` trials were
reduced together with the final checker. The output directories were
separate for each build. These checks cover one seed per configuration.
