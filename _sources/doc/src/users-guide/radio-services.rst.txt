7. Maritime radio services and spectrum organization
====================================================

.. image:: ../chapter-art/users-guide/radio-services.webp
   :class: chapter-art
   :width: 100%
   :alt: A ferry approaches a Galician harbour with a tug nearby and a coastal radio tower on the hill.

A ferry approaching port has three jobs. It should announce its position
to nearby vessels, arrange a conversation with one ship and receive a
file from the coast station. The antenna has a clear path to all of
them. Can we put all three exchanges on the same channel?

Start by writing down who should hear each message and what counts as
a reply. A service tells you what the stations are trying to accomplish.
A channel tells you where to look for signals.

Choose the exchange first
-------------------------

Suppose two ships have never met. One way to get the other ship's
attention would be to speak on a frequency you hope it monitors.
A more useful arrangement gives both ships a common place to listen
for a short call. The caller proposes a separate **working channel**
for the conversation, leaving the calling channel free for others.

This is the idea behind **digital selective calling** (DSC). A routine
individual call identifies its intended recipient by a nine-digit
**Maritime Mobile Service Identity** (MMSI). Radio energy can reach
several ships. The identity tells a listening station whether to act
on this particular request.

Now think about the position report. If the ferry had to call every
neighbour first, it would need to know which vessels were nearby
before announcing its own presence. The **Automatic Identification
System** (AIS) solves that problem with periodic broadcasts. A ship
can learn of a neighbour simply by listening. The sender cannot infer
who heard a particular position report from the act of sending it.

For the file, the ferry can use the terrestrial data service of the
**VHF Data Exchange System** (VDES). Here VHF means very high frequency.
The ship and coast station can arrange transmission opportunities and
exchange acknowledgements. Later we will follow a transfer in which
the acknowledgement goes missing.

Read a channel plan
-------------------

Open Appendix 18 of the `ITU Radio Regulations, 2024 edition
<https://www.itu.int/pub/R-REG-RR-2024>`_. Read across a row. The
first frequency column gives the frequency on which a ship transmits.
The next gives the frequency on which a coast station transmits.
A ship listening to the coast station needs the second column.
For a ship listening to another ship, follow the transmitting ship's
column. The notes alongside the rows matter as much as the numbers.

.. list-table:: Selected entries from Appendix 18, frequencies in MHz
   :header-rows: 1

   * - Designation
     - Ship transmits
     - Coast transmits
   * - 01
     - 156.050
     - 160.650
   * - 08
     - 156.400
     - —
   * - 70
     - 156.525
     - 156.525
   * - ASM 1
     - 161.950
     - 161.950
   * - AIS 1
     - 161.975
     - 161.975
   * - ASM 2
     - 162.000
     - 162.000
   * - AIS 2
     - 162.025
     - 162.025

On the two-frequency arrangement for channel 01, the coast station
replies **4.600 MHz** above the ship's transmit frequency. A ship
receiver left at 156.050 MHz could miss that reply even with an
excellent link budget. The dash on the 08 row means the table lists
no coast transmission there. In our ship-to-ship example both vessels
use the ship column.

Notice the spacing near 162 MHz. AIS 1 and AIS 2 are 50 kHz apart.
Halfway between them lies ASM 2, one of the channels for
**application-specific messages**. The designations group channels
by use. You cannot infer the next service from the next frequency.
The numbering conventions are described in `ITU-R M.1084-5, Annex 4
<https://www.itu.int/rec/R-REC-M.1084-5-201203-I/en>`_.

What changes from one coast to another?
----------------------------------------

The international table gives us a starting point for a model.
Three examples show why we must also record the region and assumptions.

* **A regional designation.** Appendix 18 note l identifies the usual
  pair for AIS and allows other frequencies to be designated regionally.
  ARDORA's :ned:`AisRadioPort` starts with receivers at 161.975 and
  162.025 MHz. Check what each receiver was tuned to at the instant
  of interest, especially after a channel management message.
* **A local arrangement.** Note m allows coordinated single-frequency
  use of certain paired channels, including 01. The 4.600 MHz separation
  we calculated describes the two-frequency arrangement. Applying it
  unconditionally to a single-frequency network would put the receiver
  on the wrong frequency.
* **A scenario choice.** Note j reserves channel 70 for DSC. Our
  simulated caller proposes channel 8 for the subsequent conversation.
  The example chooses 8. The call on 70 does not prescribe that choice.

Record the applicable channel plan, its edition, the stations' roles and
the frequencies selected in the scenario. The following exercise models
a routine call and ends at channel selection. It provides no operating
instructions for a vessel.

How long does it take to agree?
-------------------------------

Draw a time axis for each ship. The caller sends a request. The other
ship checks the address, decides whether it can accept and sends a
reply. Mark the instant at which each ship can first know the outcome.
Now erase the returning arrow at the caller's end. Which ship would
still have a reason to select the working channel?

.. code-block:: text

   Time       Caller                                Other ship
     |        Send request for channel 8  --------> Check identity
     |                                              Accept request
     |        No reply received           X-------- Send reply
     |        Wait for retry                        Select channel 8
     v        Repeat request              --------> Receive again

In the ARDORA exercise each sequence contains 640 bits sent at
1,200 bit/s. Each direction adds 20 microseconds of propagation.
The two transmissions and their travel take about

.. math::

   2 \left(\frac{640}{1200} + 20 \times 10^{-6}\right)
   \simeq 1.067\ \mathrm{s}.

The call is requested at 1 s. The scenario gives the responding operator
six seconds to act. Even before waiting for access, the earliest we
would expect confirmation is about 8.067 s on the simulation clock.
If we lose the first reply, most of the additional delay will come
from the caller's five-minute wait before retrying.

Check both ends in ARDORA
--------------------------

The ``ShipCall`` network in ``showcases/maritimeradio/MaritimeRadio.ned``
connects two :ned:`RoutineDsc` modules with fixed delays. This lets us
change the recipient or discard a reply without changing propagation.
There is no frequency-selective radio path here. The experiment tests
the exchange of messages and the state each party reaches.

From a :doc:`release build </install>` at the repository root, run the
checker with Python 3.11 or later and a C++17 compiler available.

.. code-block:: bash

   source ./setenv
   python3 showcases/maritimeradio/check.py

Read the first six cases. Each time is measured from the start of the
simulation. Compare the number of replies sent with the outcome at the
caller. Predict the last two rows before reading them.

.. list-table:: Routine calls, run 0 with seed set 1
   :header-rows: 1

   * - Case
     - Calls / replies sent
     - Caller outcome
   * - ``Call``
     - 1 / 1
     - Agrees at 8.549 s
   * - ``ChannelBusy``
     - 1 / 1
     - Agrees at 12.549 s
   * - ``Unable``
     - 1 / 1
     - Receives a refusal at 8.549 s
   * - ``LostReply``
     - 2 / 2
     - Agrees at 309.260 s
   * - ``NoReply``
     - 2 / 2
     - No confirmation
   * - ``WrongAddress``
     - 2 / 0
     - No confirmation

The baseline leaves about 0.482 s beyond our calculation. Both stations
wait for channel access. In ``ChannelBusy`` the caller cannot begin
access until 5 s, four seconds after its request. That shift explains
the four seconds added to the result. In ``Unable`` a negative answer
still completes the exchange. A confirmation timestamp alone cannot
tell you that the working channel was accepted.

In ``NoReply`` the recipient replied twice. In ``WrongAddress`` the
caller addressed 224990083 while the other ship was 224990082. The
latter ignored both requests. The checker prints −1 for both missing
confirmation times. Treat those as missing observations when
calculating delays.

For the message format see `ITU-R M.493-16, Annex 1
<https://www.itu.int/rec/R-REC-M.493-16-202312-I/en>`_. The routine
call procedures are described in `ITU-R M.541-11, Annexes 2 and 3
<https://www.itu.int/rec/R-REC-M.541-11-202311-I/en>`_. The six-second
operator delay and the two simulated identities belong to this exercise.

Which observation would settle it?
-----------------------------------

1. Two stations report that they are using channel 01. Is that enough
   to predict whether one hears the other? No. In the two-frequency
   arrangement, a ship listening for a coast station needs 160.650 MHz.
   A coast station listening for the ship needs 156.050 MHz. Check the
   local arrangement before applying either number.
2. Open ``LostReply`` in Qtenv. Pause after the first reply and before
   the repeat. Which end has selected channel 8? The recipient shows
   ``Selected channel 8`` as soon as it sends its acceptance. The caller
   still shows ``Waiting for reply`` because it missed that acceptance.
   Its five-minute timer runs from the end of the first request.
3. Suppose the ferry sends a position report instead. Would a missing
   reply tell you anything about the number of listeners? A periodic
   AIS position report requires no reply. In :doc:`Chapter 8 <ch-ais>` we follow
   the report all the way to a symbol on a chart.
