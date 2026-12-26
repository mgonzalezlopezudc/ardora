# What each ship heard and what reached shore

Two ships can choose the same slot even when both use their local
reservation tables correctly. The first test controls which announcements
reach each ship. The second follows a fleet through its first 16 seconds
of reporting after the one-minute listening period.

## Two views of the same channel

In the [local reservation test](M13716AisLocalReservations.test), two
stationary Class A ships are 2 km apart. Both start with the same nine
candidate slots on AIS 1. Seven Message 3 announcements reserve slots
2253–2259. The reports carry unavailable positions, so the ships cannot
justify reusing those slots by distance.

The two transmitters, each 10 m from one ship, announce reservations
in the remaining pair of slots. At 10 nW only the nearer ship decodes
the announcement. At 12.5 W both decode it. These powers create controlled
reception differences in the scalar model. Each run checks the received
identities and slot increments at both ships before comparing the
candidate sets, selections and actual radio starts.

| Run | Announcement near ship 0 | Announcement near ship 1 | Ship 0 slot | Ship 1 slot | Shore result |
|---|---|---|---:|---:|---|
| 0 | 2251 local | 2252 local | 2252 | 2251 | Both decoded |
| 1 | 2251 local | 2251 local | 2252 | 2252 | Both rejected |
| 2 | 2252 local | 2251 local | 2251 | 2252 | Both decoded |
| 3 | 2251 shared | 2252 local | 2252 | None | Ship 0 decoded |
| 4 | 2251 local | 2252 shared | None | 2251 | Ship 1 decoded |
| 5 | 2251 shared | 2252 shared | None | None | No transmission |

Between runs 0 and 1 only the announcement near ship 1 changes. Ship 0
must still choose slot 2252. The shore receiver sits halfway between the
ships. In run 1 it rejects two simultaneous transmissions. In run 5 it
hears neither ship because both have exhausted their candidate sets.
The observation ends after slot 2259, before either ship retries.

## Fleet entry

The [fleet test](AisFleetContention.test) uses a single ship and two
seeded fleets of 80 Class A ships. They move at 14 m/s on parallel
courses with 50 m spacing. Each ship draws its initial nominal slot
independently. The probe checks that the actual starts fit a single
75-slot cadence per ship with up to seven slots of displacement on
either side. Channels alternate and each advertised increment must
point to the next start on that channel or beyond the observation window.

The passive shore receiver is about 10 km away. The compact fleet keeps
the received powers close enough that concurrent transmissions on the
same channel fall below the configured 6 dB decoding threshold. Separate
channels can carry simultaneous reports. The probe groups actual radio
starts by absolute slot and frequency, then checks the following outcomes.

- A lone transmission must reach shore once with the same frame bits.
- Each overlapping transmission must cause a radio error in its slot
  and channel. The total must match the MAC rejection count.
- Both dense runs must include collisions and simultaneous successful
  receptions on different channels.

The test includes slot 2850, which begins at 76 s. It ends at 76.0266 s
so that the last transmissions can reach shore before slot 2851 starts.
The probe checks this margin for every burst with a 50 µs propagation
allowance. This short entry test does not estimate long-term fleet
capacity, reception under capture or delivery rates at sea.
