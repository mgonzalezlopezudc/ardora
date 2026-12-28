Appendix J. Laboratory solutions and expected results
=====================================================

These answers accompany the :doc:`three maritime labs
</tutorials/maritime/doc/labs>`. Run their commands and make a prediction
first. Counts below are for the specified configurations, run 0 and stated
settings. They are not general performance guarantees. The lab page gives
commands, measurement names and rounding rules. Zero delivery means delay
and energy per delivered reading are undefined, not zero.

Lab 1. Sound, light and delivered energy
----------------------------------------

At 12 kHz with spreading factor 1.5, the explorer gives **21.0 dB**
of transmission loss at 25 m and **57.1 dB** at 3,000 m. Step 1 uses
11.52 kHz, so those losses are predictions for the calculator settings.
Both use a sound speed of 1,500 m/s. We can compare the times directly.

.. list-table:: Where the time goes in Step 1
   :header-rows: 1

   * - Run
     - Mean delay
     - Travel time
     - Time left over
   * - Near
     - 0.2055 s
     - 0.0167 s
     - 0.1888 s
   * - Far
     - 2.1888 s
     - 2.0000 s
     - 0.1888 s

The far run keeps 15 m of vertical separation, so the sound travels
slightly more than 3,000 m. The difference disappears at this precision.
In both runs the remaining **188.8 ms** is airtime. The modem sends a
100 ms preamble followed by 888 bits at 10,000 bit/s. Raising the
threshold to −80 dBm at the far position rejects all three frames,
leaving no delivery delay to average.

At 10 m the ratio of optical powers for extinction coefficients 0.60 and
0.10 m⁻¹ is :math:`e^{-5}\approx0.00674`, with all other geometry held
fixed. For the actual threshold comparison, the 0.32 and 0.34 m⁻¹ cases
produce approximately 10.76 and 8.81 µW, respectively, against a 10 µW
threshold. Two optical readings are lost in the latter case. The acoustic
reading remains, changing **three unique shore deliveries to one**.

Multiply the recorded mean sensor power by 18 s. Hybrid uses about **4.45 J**
and the acoustic control **7.95 J**. The hybrid saves about **3.50 J**,
or 3.50 / 7.95 ≈ **44%** of the control's energy.

Now compare the two hybrid runs with different extinction coefficients.
The sensor spends 4.45 J in each. At 0.32 m⁻¹, three readings reach
shore, so each costs **1.48 J** on average. At 0.34 m⁻¹, one reading
accounts for the entire **4.45 J**. Sending the other two still costs
energy even though the buoy cannot decode them.

Return to the hybrid and acoustic controls. Both keep two radios
installed. Their idle draws are 0.05 and 0.10 W. Another minute adds
:math:`60(0.05+0.10)=9` J to each. Using the unrounded powers,
the totals become about 13.45 and 16.95 J, so the percentage saving
falls to **20.6%**. The absolute saving is unchanged. The sensor
account excludes buoy and shore energy.

Lab 2. Collision or unavailable position?
-----------------------------------------

The synchronized workload offers nine readings. ``ContentionUnscheduled``
and ``ContentionFama`` each deliver **0/9**, while ``ContentionTLohi``
delivers **9/9** for this run. Simultaneous starts can occur before a node
hears a neighbour, so listening alone does not prevent this collision. The
T-Lohi run resolves these contenders through its tone and backoff procedure.
In the first round, each sender detects two contenders. The draws are
five, six and one skipped slots. The last sender tries again at 3 s and
starts data at 3.105 s. Equal draws can still cause later contention.
At the calculator defaults each 100-byte burst occupies 0.08 s
at 10 kbit/s. Five independent Poisson sources averaging 0.15 starts
per second each give a load of :math:`G=5(0.15)(0.08)=0.06`. At least one
competing start falls in the vulnerable interval with probability
:math:`1-e^{-2G}=0.113`, about **11.3%**. Synchronized reports
violate the independent-start assumption.

At 1.5 m/s a vehicle travels 4.5 m in three seconds, and each endpoint is
2.25 m from the midpoint. The corresponding change in range to an anchor
also depends on its direction. In ``MobileLocalizedVbf`` the relay records
**0 unavailable estimates** and the buoy **3 unique readings**. In
``MobileUncompensatedVbf`` the respective counts are **3 and 0**. The
first distinguishing event is an unavailable relay estimate, not evidence
of a receiver collision. Both runs use live positions.

Which change restores forwarding? In the :ref:`motion controls
<capstone-motion-controls>`, compensating for displacement alone restores
all three deliveries. Adding fusion also gives three. Changing the timestamp
alone gives none. Delivery counts cannot tell us whether fusion improves
position accuracy. For that, compare each estimate with the vehicle's
true position at the same instant. The optional 3D run has the same two
counts as the localized 2D case in Cmdenv.

Lab 3. Contact, expiry and copies
---------------------------------

The overhead calculator gives a roughly 510 s pass at 600 km altitude and
10° elevation. With two satellites the modeled gap is about 2,387 s,
longer than the 1,800 s age allowance. With four it is about 938 s,
leaving about 862 s for access, transfer and subsequent delivery. This
idealized in-plane estimate does not establish an actual contact schedule.

In :doc:`tutorial Step 4 </tutorials/maritime/doc/index>` the sensor
samples every 3 s, but the buoy sends the queued readings 1 s apart.
The oldest reaches shore at 10.001 s. Subtract its sampling time of
1 s to get **9.001 s**. The next two arrive at ages **7.001 s** and
**5.001 s**. With ``maxRecordAge = 8s``, shore rejects only the first.
Expect **2 unique** readings and **1 expired at destination**.
The buoy still admits all three bundles because the change affects
only the shore application's age check.

``ConstellationHandover`` reports **2 handovers** on each vessel. Ship 0's
active assignment follows **1 → 0 → 2 → 0**, with zero denoting no active
satellite. In the two-pass comparison both runs acquire the second satellite,
but the delivery case reaches shore with **2 unique** readings and the
missed-contact case with **1**. Each relay reports an expiry. Follow the
individual copies in the :doc:`relay timeline
</showcases/vdes/constellation/doc/index>` before interpreting that count as
a lost unique reading. The first local copy expires at 214 s, after it was sent to shore near
110 s. The second reading enters the relay at 216.421 s and is still
waiting at the end of the missed-contact run.

The generator samples trajectories, so its selected windows differ from
the ideal overhead passes. Read the first contact triple ``0 0 240`` as
peer 0, open at 0 s, closed at 240 s. The relay uses a **1 s** spacing.
With a full queue it could start at 0, 1, …, 239 s, giving **240 possible
submissions**. The source generates just one observation, at 64 s, and
shore accepts it once. More opportunities cannot create more readings.

Chapter 49. The monitoring mission
-----------------------------------

For the :doc:`complete mission <../users-guide/monitoring-mission>`,
use the installed optical link for the first three fixed reports.
Both runs power both modems for the 34 s trial. Both
designs deliver four distinct readings per source. Only hybrid meets the
fixed sensor's 8 J budget, using 7.01 J versus 12.31 J for acoustic only.
Vehicle and buoy energy are 10.47 J and 3.79 J for hybrid, compared with
10.58 J and 5.38 J for acoustic only. These figures include idle listening
but exclude propulsion and shore-link energy. The buoy comparison
depends strongly on how much power the optical receiver draws while
busy. With busy and idle power both set to 50 mW, the hybrid buoy
uses **5.28 J**. The fixed sensor still meets its 8 J budget.

The buoy contact opens at 18 s. Eight waiting records sent at 0.5 s
intervals start by 21.5 s, so earlier underwater delivery can become
additional queue waiting. For the fixed sensor, only the sample at 13 s
reaches shore while less than 10 s old. Its receipt just after 21 s
until expiry at 23 s provides almost 2 s of fresh display time. The
vehicle's last two useful readings provide almost 5.5 s in total. Both
designs exceed the 1.5 s requirement for each source and have essentially
the same receipt times. If the fixed requirement rises to 3 s, both fail.
The 13 s sample must arrive by 20 s to earn 3 s alone, so a contact
advanced by exactly 1 s still misses the target by the transport delay.
Recheck queue order and the other source if changing the schedule.
