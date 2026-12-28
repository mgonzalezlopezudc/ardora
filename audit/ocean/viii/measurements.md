# Measurement eligibility by medium

**No held-out field estimate is available.** The [operations study](operations/README.md)
uses synthetic parameters. Its importer checks declared context and
reuses a specific 64-bit mean signal-to-noise-and-interference ratio
profile as a software control. This cannot validate a different modem.
The [IV qualification procedure](../../../showcases/observatoryiv/CALIBRATION.md)
requires known transmitted attempts including misses, a frozen decoder,
receiver statistics and a split by independent acquisition group. Sparse
bins cannot establish the prescribed uncertainty bound.

We screened the following additional source descriptions on 28 December
2026. These are metadata assessments. We did not fit raw recordings,
infer a failed packet from a missing row or treat successive samples as
independent trials.

* The [University of Texas Lake Travis acoustic collection](https://signal.ece.utexas.edu/~bevans/underwater/datasets/)
  describes 360 transmissions over one roughly 90-minute experiment,
  with multiple waveforms. The description does not establish a
  qualifying independent holdout by profile and bin.
* The [visible-light OFDM data release](https://zenodo.org/records/17256508)
  describes distance, bit-error rate and throughput by test condition.
  Those summaries do not identify each attempted frame, its outcome
  and the receiver statistic used for its decision.
* The [near-field magnetic induction experiment](https://www.cse.iitk.ac.in/users/amitangshu/ewsn_paper_ieee.pdf)
  provides useful testbed and medium comparisons. The paper alone
  does not supply an eligible per-attempt inventory with independent
  acquisition groups and the applicable receiver profile.

For a new collection, record acquisition identifiers, permissions,
geometry, medium and time, transmitted bits, offered packet identities,
receiver settings, per-attempt statistics and decoder outputs. Include
transmitter and receiver orientation for optical and magnetic links.
Commit the eligibility test and group split before consulting holdout
outcomes. Report the resulting support and residual interval per bin.
