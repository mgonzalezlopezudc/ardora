Cooperative underwater vehicles
===============================

A vehicle can broadcast a bid without either peer accepting it, or arrive at a
charging berth without permission to draw power. These seven studies trace
acoustic packets all the way to onboard decisions inside each autonomous
underwater vehicle (AUV)—separating what a vehicle knows locally from what
must survive the acoustic channel.

.. figure:: cooperation-overview.svg
   :width: 100%
   :align: center
   :alt: Three pillar cards grouping the seven cooperative AUV studies into Bids and Leader Recovery, Avoidance and Formation, and Energy and Shared Dock, with ARDORA AUV, sensor, and underwater dock icons.

   How the seven cooperative AUV studies organize around shared underwater
   decisions. Several controllers know their own position exactly while peer
   reports and dock handshakes cross the modeled acoustic channel.

Choose a cooperative mission
----------------------------

Start with :doc:`two vehicles sharing tasks <task-allocation>` or watch
:doc:`a three-vehicle recovery <../../maritime/fleet>`. For energy planning,
follow :doc:`the battery budget <energy-shared-dock>` through a charging stop.

.. list-table::
   :header-rows: 1
   :widths: 28 38 34

   * - Study
     - Decision driven by acoustic messages
     - What breaks when packets are lost
   * - :doc:`Task allocation <task-allocation>`
     - Two AUVs exchange task-cost bids
     - A missing bid leaves one or both vehicles uncommitted
   * - :doc:`Crossing avoidance <avoidance>`
     - Yielding vehicle reacts to peer velocity reports
     - Stale reports delay yielding or resumption
   * - :doc:`Cooperative tracking <observations>`
     - Followers predict a moving target from acoustic reports
     - Expired tracks force a hold until a fresh fix arrives
   * - :doc:`Formation and docking <formation-docking>`
     - Followers hold relative slots and confirm dock arrival
     - Lost confirmation stops charging even at the berth
   * - :doc:`Energy and shared dock <energy-shared-dock>`
     - AUV detours to charge and competes for one berth
     - Skipping the dock drains the battery before return
   * - :doc:`Fleet autonomy <fleet-autonomy>`
     - Three AUVs recover bids and elect a new leader
     - No strict majority forces the lone survivor to hold
   * - :doc:`Adaptive reliable dock <adaptive-reliable-dock>`
     - Vehicle retries after a lost docking grant
     - Bounded retries recover charging without deadlocking the berth

.. toctree::
   :maxdepth: 1
   :hidden:

   task-allocation
   avoidance
   observations
   formation-docking
   energy-shared-dock
   fleet-autonomy
   adaptive-reliable-dock
