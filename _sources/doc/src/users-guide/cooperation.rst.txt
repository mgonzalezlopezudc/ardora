35. Cooperation between underwater vehicles
===========================================

.. image:: ../chapter-art/users-guide/cooperation.webp
   :class: chapter-art
   :width: 100%
   :alt: Three autonomous vehicles exchange acoustic signals above a rocky shelf before separating to explore.

A fleet can agree on the rules and still disagree about the information
it has received. Before accepting a task assignment, reconstruct each
vehicle's received bid set at its decision time. A count of three
assignments alone cannot show whether three different tasks are covered.

.. _ug:underwater:cooperation:

Choose a cooperative mission
-----------------------------

Suppose three vehicles divide a survey by exchanging bids. Each
needs the full cost table to compute the assignment. If only one
misses a broadcast, two vehicles can start while the third waits.
Electing a leader has a different rule. Two votes can form a majority
of three. The same packet loss can therefore have different effects
depending on what the group has to agree on.

.. figure:: maritime/cooperative-missions-scenario.svg
   :width: 100%
   :align: center
   :alt: Three cooperative AUV acoustic scenarios: three vehicles broadcasting task bids and majority leader votes, crossing vehicles exchanging state for avoidance and formation tracking, and a vehicle negotiating a berth lease and charging confirmation with a seabed dock.

   Three cooperative mission patterns in ``showcases/maritimecooperation``.
   Each isolates a different failure mode when acoustic peer messages are lost
   or delayed.

A vehicle may know its own position exactly and still have an outdated
view of its neighbors. In ``showcases/maritimecooperation``, choose the experiment
by the information that must cross the acoustic channel. These are
independent networks. The waypoint filter above does not automatically
supply their local positions.

.. list-table::
   :header-rows: 1
   :widths: 29 33 38

   * - Experiment
     - Local and remote inputs
     - What happens when information is missing?
   * - :doc:`Task allocation </showcases/maritimecooperation/doc/task-allocation>`
       and :doc:`fleet bids </showcases/maritimecooperation/doc/fleet-autonomy>`
     - Each vehicle computes costs from its simulated position and broadcasts a bid.
     - A vehicle missing a bid holds. Another may have a complete set and commit.
   * - :doc:`Crossing avoidance </showcases/maritimecooperation/doc/avoidance>`
     - The yielding vehicle compares its motion with a peer's reported position and velocity.
     - Stale reports can prevent yielding. After a stop, missing updates can delay resumption.
   * - :doc:`Tracking </showcases/maritimecooperation/doc/observations>`
       and :doc:`formation </showcases/maritimecooperation/doc/formation-docking>`
     - Followers use local mobility and predict a target or leader from successive reports.
     - An expired report makes a follower hold. The next fresh report starts a new track.
   * - :doc:`Leader recovery </showcases/maritimecooperation/doc/fleet-autonomy>`
     - Members exchange positions in heartbeats, then vote in synchronized rounds.
     - A member needs a strict majority of the configured roster to follow a leader.
       One survivor in a fleet of three must hold.
   * - :doc:`Shared docking </showcases/maritimecooperation/doc/energy-shared-dock>`
     - The vehicle checks local energy. The station grants a lease and confirms arrival.
     - An approach can succeed while charging fails. A grant alone supplies no energy.


A cost row contains one vehicle's costs for the shared task catalogue.
In the fleet experiment a vehicle waits unless it has all rows for the
current round. Complete matrices produce a deterministic mapping that
first maximizes feasible assignments and then minimizes total travel
cost. A vehicle with a missing row holds, while another that received
all rows may proceed. The model assumes a common roster and cooperative
senders. Local feasibility can include a travel budget, battery and
reserve. The fixture isolates allocation and does not by itself model
propulsion expenditure.

Leader recovery asks a different question. A strict majority of a
configured three-vehicle roster is two votes. Two surviving members can
agree on a leader, while one survivor must hold. A stale position report
can also affect avoidance or formation following even when the local
vehicle knows its own position perfectly. These examples use simulated
local positions and do not automatically consume the filter from the
previous chapter.

In ``showcases/maritimecooperation`` compare ``FleetTaskNominal`` and
``FleetTaskRecovery`` from ``fleet-tasks.ini`` with run 0. Record each
vehicle's received rows and task identity at 3 s and 18 s. The
:doc:`fleet study </showcases/maritimecooperation/doc/fleet-autonomy>`
provides the reference comparison and the loss and recovery details.
Matching assignment counts without checking identities can hide duplicate
commitments. A bid arriving after the decision cannot explain an earlier
choice.

Can the fleet agree after losing a round?
-----------------------------------------

.. video:: /showcases/maritimecooperation/doc/fleet-recovery.mp4
   :width: 100%
   :playsinline:
   :alt: Three vehicles broadcast costs, hold position after a failed round and exchange bids again.

Pause at simulation time **3 s**. Each vehicle has broadcast once.
Count rows accepted by peers before you assign a task. Noise has
prevented every peer reception, so all three wait. In the second
round each of three broadcasts reaches two peers. Check for six
accepted rows before the **18 s** decision. Use the
:ref:`fleet log <maritime-fleet-cmdenv>` to recover each vehicle's
choice. The video gives the steps equal screen time. Read the
simulation timestamps to measure the delay.

Exercises
---------

1. With a roster of three, how many votes make a strict majority? **Two**.
   With five, the answer is **three**, even if only two remain reachable.
2. Three reported assignments have task identities A, A and B. Only
   **two distinct tasks** are covered. Count ownership as well as messages.
3. Compare the nominal and recovery task runs. Mark each received bid
   against the decision deadline and confirm whether each controller had
   a complete current-round matrix. Check recovery in a later round.

Continue with :doc:`docking` to budget the energy and coordinate access
to a shared berth.
