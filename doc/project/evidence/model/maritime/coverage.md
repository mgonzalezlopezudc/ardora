# Maritime numeric observation coverage

The [checks](../../protocol/maritime/checks.md) define the observations. See the [dependency assessment](../../../audit/campaign/dependencies.md) for results and limits.

| Feature | Check | Fixture | Runs | Evidence boundary |
| --- | --- | --- | --- | --- |
| MAR-F-NUMERIC | MAR-C-NUMERIC | [MarineNumericObservation](../../../../../tests/protocol/maritime/MarineNumericObservation.test) | 0–6 | Threshold and zero runs supply the byte observations. The other configurations check reporting and lifecycle. |
