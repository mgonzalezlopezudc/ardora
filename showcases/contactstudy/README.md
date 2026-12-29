# A research vessel between the buoy and shore

The buoy can hand a reading to the vessel at 72 s, but the vessel cannot
reach shore until 98 s. Does a successful handoff tell the scientist that
the reading arrived? Follow one observation through the [native network](ContactStudy.ned)
and compare the outcomes in the [results](../../audit/ocean/contactstudy/README.md).

Start in the root of a Git checkout with the [ARDORA environment](../../README.md#build-ardora)
active. Use Python 3.11 or later. Each native run uses a fresh directory.

~~~bash
work=$(mktemp -d)
study=showcases/contactstudy
python3 "$study/native.py" "$work/release"
cmp "$work/release/controls.json" audit/ocean/contactstudy/controls.json
python3 "$study/native.py" "$work/debug" --mode debug
cmp "$work/release/controls.json" "$work/debug/controls.json"
~~~

The [configuration](omnetpp.ini) extends the [unified gateway](../maritimegatewayvde/unified/README.md).
The first case uses its original network with only the acoustic path open
at the sensor. All remaining cases add an IP relay halfway along the
300 m acoustic path and a collection vessel with two BPv7 contacts.
The vessel's position in the contact schedule represents its voyage.
Its Ethernet links model opportunities for bundle exchange. Motion,
radio coverage and link establishment on those two contacts are outside
this experiment. The existing VDE paths use their radio models.

1. Compare `AcousticDirect` and `RelayTer`. The latter needs another
   176.8 ms to transmit the observation. Look at the queue before
   predicting how much later it will reach shore.
2. In `RelaySat`, compare the receipt and completion times. The
   ground station can receive the data before the vessel gets a reply.
3. In `Collect` open `Collect.csv` and `Collect-dtn.csv`. The same
   gateway events appear twice because each recorder follows a different
   sink. The 33 bytes in `wire_hex` identify the reading at each handoff.
4. Compare `Miss` and `PlanMiss`. Both have a late shore contact.
   Only the planned route can skip the first transmission. The local
   bundle service still accepts the record. Check the submitted counts
   at both nodes and where a copy expires.
5. Compare `Routine` with `Urgent`. The two configurations have the
   same active services. A tighter observation lifetime changes which
   services qualify for the energy comparison.

## Repeat the route comparison

The [scaled study](routes.py) uses the measured service delays as
fixed inputs to a Python model. The checked-in controls also allow it
to run on a machine without OMNeT++. To supply new measurements pass
`--controls "$work/release/controls.json"` and use a fresh output directory.

~~~bash
python3 "$study/routes.py" "$work/routes"
cmp "$work/routes/routes.csv" audit/ocean/contactstudy/routes.csv
python3 -m unittest discover -s "$study"
~~~

Open `seed-13001.json` in the output directory. In `body.result`, find
one source and sequence in `offers` and follow the same index in the
`events` of each arm. The event records keep the acoustic attempt
count, queue time, ready bearers, route and final disposition. Times
are absolute seconds except for queue duration and lifetime. A missing
receipt remains missing even if a bearer has accepted a record.
The [campaign protocol](../../tests/maritime/research.md#resume-a-paired-study)
describes the seed blocks and the rules for reuse.
