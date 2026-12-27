# Review the acoustic control packets

Run each fixture with `MODE=release tests/run-test` followed by its path
from the repository root, then repeat with `MODE=debug`. Both peers
use the immediate modem. The fixtures build their own bytes so a shared
codec error cannot make two peers agree accidentally.

* [OceanAccess](OceanAccess.test) verifies the literal reference beacon
  at 1.110 s. A complete probe reaches the reference at 1.220 s and
  returns a stamped reply at 1.330 s. Three runs remove a byte, set the
  sequence to zero or set a reserved bit. Require the initial beacon and silence thereafter.
  The [timing study](../../../showcases/oceanaccess/README.md) covers
  client fitting and expiry separately.
* [OceanControl](OceanControl.test) observes the first two measurements,
  issues a 2,000 ms write at 6.740 s and checks the first reply at 7.260 s.
  A 160 ms frame and 100 ms propagation put the command at the agent
  at 7 s. A repeated write gets identical bytes. A write to read-only
  status gets a refusal. Require acquisitions at 0, 5, 10, 12 and 14 s,
  each delivered 283.2 ms later. The [observatory](../../../showcases/livingocean/README.md)
  adds the slotted modem and a simultaneous-command case.
