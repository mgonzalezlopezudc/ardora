# Reduced linked-district workload

This standalone Python 3 experiment uses 16 districts, 512 identified collectors and 32,768 individually identified sensor offers. It compares isolated districts against cross-district interference and shared backhaul, separately and together. It is an aggregate algorithmic workload, not a 32,768-node native ARDORA or OMNeT++ simulation. See the [experiment report and archived evidence](../../../audit/ocean/viii/region/README.md).

From the repository root, using a fresh path and one process:

```sh
python3 -m unittest discover -s showcases/observatoryviii/region -v
python3 showcases/observatoryviii/region/study.py /var/tmp/ard8-reg-new
python3 showcases/observatoryviii/region/verify.py /var/tmp/ard8-reg-new
```

The archive contains one common input inventory per seed, per-case per-sensor outcomes, collector contact and capacity ledgers, district summaries and SHA-256 hashes. The verification command checks replay against every archived output, including offer identity and byte hashes. Python's standard library is sufficient.
