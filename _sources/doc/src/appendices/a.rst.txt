Appendix A. Maritime terminology and abbreviations
==================================================

Use this glossary to translate a maritime description into a model input or
observable. A vessel's heading and its track, for example, are different
quantities even when they happen to have the same direction.

.. list-table:: Navigation and environment
   :header-rows: 1
   :widths: 23 43 34

   * - Term
     - Meaning
     - Check in an experiment
   * - Heading
     - Direction the vessel's bow points, often measured clockwise from true north.
     - Do not substitute it for ground motion in a current.
   * - COG / SOG
     - Course and speed over ground give direction and magnitude of motion relative to Earth.
     - A pair of position fixes gives an average ground velocity, not necessarily heading.
   * - Fix / track
     - A position estimate at a time / a sequence of such estimates.
     - Record the time and coordinate reference of each fix.
   * - Knot / nautical mile
     - One nautical mile per hour / exactly 1,852 metres.
     - Convert both speed and time before calculating distance.
   * - Datum
     - Reference for a position or height measurement.
     - A tide-gauge height and seabed elevation require compatible vertical datums.
   * - Bathymetry
     - Description of underwater bottom elevations or depths.
     - Check the entire vehicle path, not only its endpoints.
   * - Slant range
     - Three-dimensional distance between endpoints.
     - Include vertical separation in underwater propagation delay.
   * - Sound-speed profile
     - Sound speed as a function of depth, sometimes abbreviated SSP.
     - A constant-speed travel time is an approximation to a profile-dependent path.

.. list-table:: Systems and communication
   :header-rows: 1
   :widths: 23 43 34

   * - Abbreviation
     - Meaning
     - Distinction
   * - AIS / MMSI
     - Automatic Identification System / Maritime Mobile Service Identity.
     - MMSI identifies a station. Reception of its report does not prove delivery of other traffic.
   * - VDES / ASM
     - VHF Data Exchange System / Application-Specific Messages.
     - VDES includes AIS, ASM and terrestrial and satellite data exchange.
   * - VDE-TER / VDE-SAT
     - Terrestrial / satellite VHF data exchange.
     - Shore grants and satellite visibility offer resources, not delivery confirmation.
   * - AUV
     - Autonomous underwater vehicle.
     - Motion can make sequential range measurements inconsistent with a single position.
   * - DBR / VBF
     - Depth-Based Routing / Vector-Based Forwarding.
     - Forwarding decisions use different geometric information.
   * - DTN / BPv7
     - Delay- or Disruption-Tolerant Networking / Bundle Protocol version 7.
     - A stored bundle can expire before an end application accepts its contents.
   * - LEO / pass
     - Low Earth orbit / an interval satisfying a visibility criterion.
     - A pass is an opportunity. Schedule and capacity still matter.

For examples and context, see :doc:`../users-guide/chart`,
:doc:`../users-guide/ch-vdes`, :doc:`../users-guide/localization` and
:doc:`../users-guide/ch-bundles`.
