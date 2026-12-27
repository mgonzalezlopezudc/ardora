Interactive maritime physics explorer
=====================================

.. image:: ../../../doc/src/chapter-art/photorealistic/double-the-range.svg
   :alt: Follow one pulse across two distances. How much power remains when the range doubles?

Double the distance between an acoustic transmitter and a hydrophone.
How much power do you lose? If the same energy spreads over a sphere
of twice the radius, it covers four times the area. The intensity
falls by :math:`10\log_{10}4 \approx 6` dB.

Keep that answer as a reference. A real path may lose additional
energy to absorption. If absorption costs :math:`a` dB per kilometre,
doubling a 1 km path adds :math:`a` dB of absorption. Doubling a 100 m
path adds only :math:`0.1a` dB. The spreading penalty is the same in
both comparisons under the spherical assumption.

Use the first calculator to try the two distances at the same frequency.
Set the spreading factor to 2 for spherical spreading. Then restore
the default of 1.5 before continuing.
In the other six calculators, make one prediction before moving a
control. Where a panel offers an INI fragment, transfer it only after
checking which effects the corresponding ARDORA model includes.

.. raw:: html

   <style>
     .mpe-panel {
       overflow-wrap: anywhere;
       border: 1px solid rgba(128, 128, 128, 0.3);
       border-radius: 8px;
       padding: 0.75em;
       line-height: 1.35;
       background: rgba(128, 128, 128, 0.04);
     }
     .mpe-grid {
       display: grid;
       grid-template-columns: repeat(auto-fit, minmax(min(100%, 12em), 1fr));
       gap: 0.6em 1em;
       margin-bottom: 0.75em;
     }
     .mpe-control label {
       display: flex;
       justify-content: space-between;
       gap: 0 0.5em;
       flex-wrap: wrap;
       font-size: 0.9em;
       font-weight: 600;
     }
     .mpe-control input[type="range"] {
       width: 100%;
       display: block;
       margin: 0.2em 0 0;
       accent-color: #145b91;
     }
     .mpe-val {
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       color: #145b91;
       white-space: nowrap;
     }
     .mpe-results {
       display: grid;
       grid-template-columns: repeat(auto-fit, minmax(min(100%, 10em), 1fr));
       gap: 0.4em;
     }
     .mpe-card {
       padding: 0.35em 0.5em;
       border-radius: 6px;
       border: 1px solid rgba(128, 128, 128, 0.25);
       background: rgba(128, 128, 128, 0.06);
     }
     .mpe-card-label {
       font-size: 0.9em;
       opacity: 0.82;
     }
     .mpe-card-value {
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       font-weight: 700;
     }
     .mpe-badge-ok { color: #007669; }
     .mpe-badge-warn { color: #d98218; }
     .mpe-badge-bad { color: #c84b31; }
     .mpe-note {
       margin-top: 0.6em;
       font-size: 0.9em;
       opacity: 0.85;
     }
     .mpe-ini-box {
       margin-top: 0.6em;
     }
     .mpe-ini-head {
       display: flex;
       flex-wrap: wrap;
       gap: 0.5em;
       justify-content: space-between;
       align-items: center;
       padding-top: 0.5em;
       border-top: 1px solid rgba(128, 128, 128, 0.25);
       font-size: 0.9em;
       font-weight: 600;
     }
     .mpe-ini-head button {
       padding: 0.25em 0.6em;
       border: 1px solid rgba(20, 91, 145, 0.5);
       border-radius: 5px;
       background: rgba(20, 91, 145, 0.12);
       color: inherit;
       cursor: pointer;
       font-size: inherit;
       font-weight: 600;
     }
     .mpe-ini-head button:hover {
       background: #145b91;
       color: #ffffff;
     }
     .mpe-panel .mpe-ini-pre[hidden] {
       display: none;
     }
     .mpe-panel .mpe-ini-pre {
       margin: 0.5em 0 0;
       padding: 0.6em;
       background: rgba(128, 128, 128, 0.05);
       font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
       font-size: min(0.8em, 13px);
       line-height: 1.35;
       overflow-x: auto;
       white-space: pre;
     }
   </style>

.. _maritime-explorer-acoustic:

1. How much sound reaches the hydrophone?
-----------------------------------------

A hydrophone converts underwater pressure variations into an electrical
signal. As a sound wave spreads, its energy reaches a larger area.
Absorption removes additional energy along the path. Both affect received
power, while distance and sound speed determine travel time.

A signal travels 25 m at 1,500 m/s in **16.7 ms**. Set the
distance to 25 m and check the delay. The :doc:`tutorial <index>`
times a complete frame as well, so the buoy's application has to
wait longer. Now move the receiver to 1,000 m. At 12 kHz and a
spreading factor of 1.5 the model predicts **46.6 dB** of loss.

The calculator evaluates absorption at the carrier frequency. It adds
ambient noise in 10 Hz bins. The entire listening band must fit
between 1 and 50 kHz. For example, at a centre frequency of 2 kHz
the widest supported band is 2 kHz. No other transmitter is active.
The signal-to-noise ratio alone cannot tell you whether a modem will
decode the frame.

**Try a different carrier.** Compare 12 and 25 kHz at 1 km,
then again at 2 km. Keep the other controls at their defaults.
Which setting gives more SNR? See :ref:`why the answer changes
with distance <ug:acoustic:carrier>`.

**Trying the settings in Step 1.** Make a copy of the tutorial INI
in the same directory. Remove the fixed ``backgroundNoise.power``
line from ``[General]`` and insert the generated settings under
``[Config Step1]``. Select that copy with ``-f``. Set the node positions
separately. The distance slider only changes the calculation here.

At the initial settings, noise alone exceeds the :ned:`AcousticReceiver`
default energy detection threshold of −85 dBm. The radio would see
a busy channel at startup. The snippet uses −50 dBm from the
:doc:`acoustic showcase </showcases/acoustic/doc/index>` as an example.
Check that the threshold stays above the noise power when you change
the band or wind. Setting it too high can hide other senders from
carrier sensing. Receiver sensitivity separately limits which signals
the modem can decode.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-acoustic">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="ac-freq">Center frequency <span class="mpe-val" id="ac-freq-val">12.0 kHz</span></label>
           <input type="range" id="ac-freq" min="2" max="45" step="0.5" value="12">
         </div>
         <div class="mpe-control">
           <label for="ac-dist">Distance <span class="mpe-val" id="ac-dist-val">1000 m</span></label>
           <input type="range" id="ac-dist" min="10" max="10000" step="5" value="1000">
         </div>
         <div class="mpe-control">
           <label for="ac-k">Spreading factor (k) <span class="mpe-val" id="ac-k-val">1.50</span></label>
           <input type="range" id="ac-k" min="1.0" max="2.0" step="0.05" value="1.5">
         </div>
         <div class="mpe-control">
           <label for="ac-ptx">TX power <span class="mpe-val" id="ac-ptx-val">10.0 W</span></label>
           <input type="range" id="ac-ptx" min="0.5" max="100" step="0.5" value="10">
         </div>
         <div class="mpe-control">
           <label for="ac-bw">Bandwidth <span class="mpe-val" id="ac-bw-val">4000 Hz</span></label>
           <input type="range" id="ac-bw" min="500" max="8000" step="100" value="4000">
         </div>
         <div class="mpe-control">
           <label for="ac-ship">Shipping activity (s) <span class="mpe-val" id="ac-ship-val">0.50</span></label>
           <input type="range" id="ac-ship" min="0" max="1" step="0.05" value="0.5">
         </div>
         <div class="mpe-control">
           <label for="ac-wind">Wind speed <span class="mpe-val" id="ac-wind-val">5.0 m/s</span></label>
           <input type="range" id="ac-wind" min="0" max="15" step="0.5" value="5">
         </div>
       </div>
       <div id="ac-band-warning" role="alert" hidden>
         The band extends outside 1–50 kHz. Reduce the bandwidth or move the carrier toward the middle of the band.
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Thorp absorption</div>
           <div class="mpe-card-value" id="ac-out-alpha">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Transmission loss</div>
           <div class="mpe-card-value" id="ac-out-tl">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received power</div>
           <div class="mpe-card-value" id="ac-out-prx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Wenz band noise</div>
           <div class="mpe-card-value" id="ac-out-noise">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received SNR</div>
           <div class="mpe-card-value" id="ac-out-snr">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Propagation delay (1500 m/s)</div>
           <div class="mpe-card-value" id="ac-out-delay">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <code>AcousticPathLoss::computeTransmissionLoss</code> (with <code>referenceDistance = 1 m</code>) and
         <a href="../../../ned/ardora.physicallayer.wireless.acoustic.AcousticBackgroundNoise.html"><code>AcousticBackgroundNoise</code></a> (10 Hz bin integration across <code>[f - B/2, f + B/2]</code>).
       </div>
     </div>

.. _maritime-explorer-optical:

2. How clear must the water be for light?
-----------------------------------------

Particles and dissolved substances in water scatter and absorb light. The
extinction coefficient combines these losses in this calculation. A larger
coefficient means less power survives each metre. Alignment is a separate
requirement.

Here the receiver collects a fraction of a light beam. Doubling
the range reduces that fraction and also doubles the length of
water the light has to cross. Isolate the second effect by changing
water clarity at a fixed distance.

Keep the receiver on the beam axis. At 10 m, increasing the
extinction coefficient from 0.10 to 0.60 per metre multiplies
received power by :math:`e^{-5}`, leaving less than 1% of its former
value. Watch the margin fall through zero as you reduce water clarity.
A positive margin assumes the beam still reaches the aperture.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-optical">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="op-dist">Range <span class="mpe-val" id="op-dist-val">10.0 m</span></label>
           <input type="range" id="op-dist" min="2" max="60" step="0.5" value="10">
         </div>
         <div class="mpe-control">
           <label for="op-ext">Extinction coeff (c) <span class="mpe-val" id="op-ext-val">0.10 /m</span></label>
           <input type="range" id="op-ext" min="0.05" max="1.50" step="0.01" value="0.10">
         </div>
         <div class="mpe-control">
           <label for="op-beam">Beam half-angle <span class="mpe-val" id="op-beam-val">20 deg</span></label>
           <input type="range" id="op-beam" min="5" max="60" step="1" value="20">
         </div>
         <div class="mpe-control">
           <label for="op-ap">Aperture area <span class="mpe-val" id="op-ap-val">0.010 m²</span></label>
           <input type="range" id="op-ap" min="0.001" max="0.050" step="0.001" value="0.010">
         </div>
         <div class="mpe-control">
           <label for="op-ptx">Emitted power <span class="mpe-val" id="op-ptx-val">1.0 W</span></label>
           <input type="range" id="op-ptx" min="0.1" max="10.0" step="0.1" value="1.0">
         </div>
         <div class="mpe-control">
           <label for="op-sens">Rx sensitivity <span class="mpe-val" id="op-sens-val">10 uW</span></label>
           <input type="range" id="op-sens" min="1" max="100" step="1" value="10">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Beer-Lambert factor</div>
           <div class="mpe-card-value" id="op-out-bl">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Total link gain</div>
           <div class="mpe-card-value" id="op-out-gain">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Received power</div>
           <div class="mpe-card-value" id="op-out-prx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Margin vs sensitivity</div>
           <div class="mpe-card-value" id="op-out-margin">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Link status</div>
           <div class="mpe-card-value" id="op-out-status">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <code>OpticalPathLoss::Geometry::computeGain</code> for boresight-aligned transceivers
         (<code>minimumDistance = 5 m</code>, far-field criterion <code>apertureRadius / distance &le; 0.01</code>).
         The defaults match Tutorial Step 3. For Lab 1, keep the 10 m range and
         compare extinction coefficients of 0.32 and 0.34 per metre against
         the 10 µW sensitivity. The snippet records range in a comment.
         Node positions and headings in the simulation determine the actual link geometry.
       </div>
     </div>

.. _maritime-explorer-dbr:

3. How long can a relay or a moving vehicle wait?
-------------------------------------------------

Depth-based routing (DBR) favours a relay that has made more upward
progress toward a surface sink. Relays wait before forwarding so that a
better-positioned relay can transmit first and the others can hear it and
cancel. Propagation delay limits how quickly that cancellation can arrive.

Use the :doc:`two-relay experiment </doc/src/users-guide/relay-timing>`
to check the timer. Set the range to 150 m, the scale to 30 m and
the sound speed to 1,500 m/s. Compare progress of 100 m and 70 m.
The holds differ by 200 ms. Double the scale. How much time does
the faster relay now have to get a copy to the slower one?

Try the endpoints. With zero progress a relay declines to forward.
With progress equal to the full range it can forward immediately.
Only the second case has a zero-length timer. The sliders keep
both progress and scale within the assumed range.

The last two controls pose a separate navigation question. How far
does a vehicle travel between the first and last range measurements?
For straight motion at constant speed each endpoint is half the
total travel from the midpoint. This displacement gives a sense of
scale. Actual position error depends on the directions to the anchors.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-dbr">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="dbr-r">Assumed DBR range (R) <span class="mpe-val" id="dbr-r-val">300 m</span></label>
           <input type="range" id="dbr-r" min="50" max="1000" step="10" value="300">
         </div>
         <div class="mpe-control">
           <label for="dbr-prog">Depth progress (Δd) <span class="mpe-val" id="dbr-prog-val">150 m</span></label>
           <input type="range" id="dbr-prog" min="0" max="300" step="5" value="150">
         </div>
         <div class="mpe-control">
           <label for="dbr-delta">DBR timer scale (δ) <span class="mpe-val" id="dbr-delta-val">50 m</span></label>
           <input type="range" id="dbr-delta" min="10" max="200" step="5" value="50">
         </div>
         <div class="mpe-control">
           <label for="dbr-c">Sound speed (c) <span class="mpe-val" id="dbr-c-val">1500 m/s</span></label>
           <input type="range" id="dbr-c" min="1450" max="1550" step="5" value="1500">
         </div>
         <div class="mpe-control">
           <label for="auv-v">AUV speed (v) <span class="mpe-val" id="auv-v-val">2.0 m/s</span></label>
           <input type="range" id="auv-v" min="0" max="5" step="0.1" value="2.0">
         </div>
         <div class="mpe-control">
           <label for="auv-dt">Sequential round span (ΔT) <span class="mpe-val" id="auv-dt-val">4.0 s</span></label>
           <input type="range" id="auv-dt" min="0.5" max="15" step="0.5" value="4.0">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">DBR holding time</div>
           <div class="mpe-card-value" id="dbr-out-hold">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">One-way travel at range R</div>
           <div class="mpe-card-value" id="dbr-out-prop">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">AUV travel during round</div>
           <div class="mpe-card-value" id="auv-out-travel">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Distance from midpoint to either end</div>
           <div class="mpe-card-value" id="auv-out-drift">—</div>
         </div>
       </div>
       <div class="mpe-note">
         The timer uses <code>2R(R − Δd)/(cδ)</code> for positive progress.
         A relay cancels a pending copy only if it receives a qualifying packet
         before sending. Allow for frame duration as well as propagation.
         The snippet adjusts an existing DBR configuration. The packet and
         the relay supply the two depths independently.
       </div>
     </div>

.. _maritime-explorer-vdesat:

4. Will a reading survive until the next pass?
----------------------------------------------

Elevation is the angle of a satellite above the observer’s local horizon.
A higher minimum excludes low passes or their ends, where the path through
the atmosphere and the distance to the satellite are greater.

Raise the minimum elevation. You exclude the part of the pass
closest to the horizon, shortening both the longest radio path and
the time available to send. Compare the gap between passes with the
maximum age of a reading. How much time would remain for delivery?

At the defaults, a sample taken just as one pass ends must wait
about 938 s for the next. A 900 s age limit is already too short.
Increase the limit to 960 s. How much time can the queue, uplink
and ground relay share? About 22 s. Check the
:doc:`pass diagram </doc/src/users-guide/satellite>` before changing
the elevation limit.

This estimate assumes evenly spaced satellites passing directly
overhead on a circular orbit around a spherical Earth. It uses the
elevation limit alone. Check the additional 3,000 km range limit and
bulletin timing in :doc:`/doc/src/users-guide/satellite` before treating
a visible interval as a service opportunity. Pacing limits submissions.
The receiving application can accept fewer records.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-vdesat">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="sat-alt">Orbital altitude (h) <span class="mpe-val" id="sat-alt-val">600 km</span></label>
           <input type="range" id="sat-alt" min="400" max="1200" step="25" value="600">
         </div>
         <div class="mpe-control">
           <label for="sat-el">Min elevation angle <span class="mpe-val" id="sat-el-val">10 deg</span></label>
           <input type="range" id="sat-el" min="5" max="45" step="1" value="10">
         </div>
         <div class="mpe-control">
           <label for="sat-n">Satellites in plane <span class="mpe-val" id="sat-n-val">4</span></label>
           <input type="range" id="sat-n" min="1" max="16" step="1" value="4">
         </div>
         <div class="mpe-control">
           <label for="sat-pace">DTN pacingSeconds <span class="mpe-val" id="sat-pace-val">0.5 s</span></label>
           <input type="range" id="sat-pace" min="0.1" max="2.0" step="0.1" value="0.5">
         </div>
         <div class="mpe-control">
           <label for="sat-age">Sink maxRecordAge <span class="mpe-val" id="sat-age-val">900 s</span></label>
           <input type="range" id="sat-age" min="60" max="3600" step="60" value="900">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Range at minimum elevation</div>
           <div class="mpe-card-value" id="sat-out-slant">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">One-way delay (zenith to elevation limit)</div>
           <div class="mpe-card-value" id="sat-out-delay">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Overhead pass duration</div>
           <div class="mpe-card-value" id="sat-out-pass">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">In-plane revisit gap</div>
           <div class="mpe-card-value" id="sat-out-gap">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Submission limit per contact</div>
           <div class="mpe-card-value" id="sat-out-cap">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Age budget after the gap</div>
           <div class="mpe-card-value" id="sat-out-fresh">—</div>
         </div>
       </div>
       <div class="mpe-note">
         The orbit model estimates the gap between overhead passes. The exported
         contact uses the pass duration rounded to whole seconds. A queued bundle
         can leave at opening, then every <code>pacingSeconds</code> until just
         before closure. The limit assumes no earlier pacing constraint.
         For a record created at closure, the gap alone consumes part or all
         of <code>maxRecordAge</code>. Queueing and delivery take additional time.
         The sink rejects records at or beyond the age limit.
       </div>
     </div>

.. _maritime-explorer-mac:

5. How long is a packet exposed to collisions?
----------------------------------------------

Start with 100 bytes at 10 kbit/s. The bits occupy 80 ms, excluding
any separate preamble. A signal travelling 150 m takes 100 ms. A
sender can finish this entire burst before a peer hears its first bit.

Move the receiver in the :doc:`two-sensor timeline
</doc/src/users-guide/sharing>`. Find a case in which transmitters
take turns yet the receiver hears both signals at once.

Suppose your burst lasts one second at the receiver. Another one-second burst
starting half a second earlier overlaps the first half of yours. A burst
starting half a second later overlaps the second half. The full interval in
which a competing start can cause overlap spans two frame times.

For unslotted ALOHA the panel adds the load from all nodes. With independent
Poisson starts and an average of :math:`G` starts per frame time, the
probability of at least one competing start is :math:`1-e^{-2G}`. Periodic or
synchronised starts change that calculation. The receiver may still decode a
stronger burst during an overlap. The next two calculations answer different
questions.

* **Slotted FAMA.** How much room must one control frame have?
  Add its 250 ms budget to the one-way travel time and the guard.
  The data exchange can occupy several slots. Changing the data
  length changes the ALOHA estimate, leaving this control bound alone.
* **Tone access.** How long do peers listen before sending data?
  ARDORA fixes the contention phase at 105 ms. Its slot guard must
  be at least 205 ms. The design assumes peer flight times of 10 to
  100 ms. Increasing the slot guard cannot make a late tone arrive
  during the listening phase.

With five stations, compare the :ref:`first contention round
<ug:tone-round>` with this independent-traffic calculation.
Five assigned pilots do not imply five simultaneous senders.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-mac">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="mac-n">Nodes in each example (N) <span class="mpe-val" id="mac-n-val">5</span></label>
           <input type="range" id="mac-n" min="2" max="16" step="1" value="5">
         </div>
         <div class="mpe-control">
           <label for="mac-len">Frame size (L) <span class="mpe-val" id="mac-len-val">100 B</span></label>
           <input type="range" id="mac-len" min="32" max="512" step="1" value="100">
         </div>
         <div class="mpe-control">
           <label for="mac-rate">Bitrate (R) <span class="mpe-val" id="mac-rate-val">10 kbps</span></label>
           <input type="range" id="mac-rate" min="1" max="30" step="1" value="10">
         </div>
         <div class="mpe-control">
           <label for="mac-dist">Max link range (D) <span class="mpe-val" id="mac-dist-val">150 m</span></label>
           <input type="range" id="mac-dist" min="50" max="3000" step="50" value="150">
         </div>
         <div class="mpe-control">
           <label for="mac-guard">Guard time (t_g) <span class="mpe-val" id="mac-guard-val">250 ms</span></label>
           <input type="range" id="mac-guard" min="50" max="500" step="25" value="250">
         </div>
         <div class="mpe-control">
           <label for="mac-lam">Rate per node (λ) <span class="mpe-val" id="mac-lam-val">0.15 pkt/s</span></label>
           <input type="range" id="mac-lam" min="0.02" max="0.50" step="0.01" value="0.15">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Time to send the bits (no preamble)</div>
           <div class="mpe-card-value" id="mac-out-tx">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Max propagation (τ_max)</div>
           <div class="mpe-card-value" id="mac-out-prop">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Pure ALOHA overlap probability</div>
           <div class="mpe-card-value" id="mac-out-aloha">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">FAMA control slot minimum</div>
           <div class="mpe-card-value" id="mac-out-fama">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Pilot span including gaps</div>
           <div class="mpe-card-value" id="mac-out-pilots">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">T-Lohi contention round</div>
           <div class="mpe-card-value" id="mac-out-cr">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Pilot centres are 400 Hz apart. Each band is 200 Hz wide.
         The snippet reserves at least a 120 B MTU, adds header and preamble
         time when sizing slots, and assigns one pilot per station on a single
         shared radio medium. At N = 5 it uses the capstone node names.
         Otherwise it assumes a node array. Check all peer paths and
         detectability before using these settings.
         <strong id="mac-warning" role="status"></strong>
       </div>
     </div>

.. _maritime-explorer-ocean:

6. How do depth and motion change the signal?
---------------------------------------------

Temperature, salinity and pressure affect sound speed in seawater. A change
in speed with depth can bend sound paths. It is different from a current,
which transports water and can move a vehicle relative to the seabed.

A sound-speed profile (SSP) describes how fast a disturbance
travels at each depth. A current moves the water itself. Change
depth to compare these two speeds, then vary the component of
vehicle velocity along the acoustic path. Only that radial component
enters the Doppler estimate here. See the
:doc:`link chapter </doc/src/users-guide/channel-models>` for the assumptions
behind the sound channel and the power penalty.

.. raw:: html

     <div class="mpe-panel" id="mpe-panel-ocean">
       <div class="mpe-grid">
         <div class="mpe-control">
           <label for="oc-depth">Operating depth (d) <span class="mpe-val" id="oc-depth-val">200 m</span></label>
           <input type="range" id="oc-depth" min="0" max="3000" step="25" value="200">
         </div>
         <div class="mpe-control">
           <label for="oc-grad">Thermocline gradient <span class="mpe-val" id="oc-grad-val">-0.08 /s</span></label>
           <input type="range" id="oc-grad" min="-0.20" max="0.05" step="0.01" value="-0.08">
         </div>
         <div class="mpe-control">
           <label for="oc-curr">Surface current (u₀) <span class="mpe-val" id="oc-curr-val">0.50 m/s</span></label>
           <input type="range" id="oc-curr" min="0" max="2.0" step="0.05" value="0.50">
         </div>
         <div class="mpe-control">
           <label for="oc-decay">Current decay depth <span class="mpe-val" id="oc-decay-val">50 m</span></label>
           <input type="range" id="oc-decay" min="10" max="200" step="10" value="50">
         </div>
         <div class="mpe-control">
           <label for="oc-vrad">Radial AUV speed (v_r) <span class="mpe-val" id="oc-vrad-val">2.5 m/s</span></label>
           <input type="range" id="oc-vrad" min="0" max="6.0" step="0.1" value="2.5">
         </div>
         <div class="mpe-control">
           <label for="oc-fc">Carrier frequency (f_c) <span class="mpe-val" id="oc-fc-val">12.0 kHz</span></label>
           <input type="range" id="oc-fc" min="2" max="40" step="0.5" value="12">
         </div>
         <div class="mpe-control">
           <label for="oc-bcoh">Coherence BW (B_coh) <span class="mpe-val" id="oc-bcoh-val">20 Hz</span></label>
           <input type="range" id="oc-bcoh" min="5" max="100" step="5" value="20">
         </div>
       </div>
       <div class="mpe-results">
         <div class="mpe-card">
           <div class="mpe-card-label">Linear SSP c(d)</div>
           <div class="mpe-card-value" id="oc-out-lin">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Munk SOFAR c(d)</div>
           <div class="mpe-card-value" id="oc-out-munk">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Ekman current u(d)</div>
           <div class="mpe-card-value" id="oc-out-curr">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Acoustic Doppler shift</div>
           <div class="mpe-card-value" id="oc-out-df">—</div>
         </div>
         <div class="mpe-card">
           <div class="mpe-card-label">Doppler SNR penalty</div>
           <div class="mpe-card-value" id="oc-out-pen">—</div>
         </div>
       </div>
       <div class="mpe-note">
         Matches <a href="../../../ned/ardora.physicallayer.wireless.acoustic.AcousticSspPropagation.html"><code>AcousticSspPropagation</code></a> (linear/Munk), <a href="../../../ned/ardora.mobility.single.OceanCurrentMobility.html"><code>OceanCurrentMobility</code></a>
         (<code>u₀ exp(-d / D_decay)</code>), and <a href="../../../ned/ardora.physicallayer.wireless.acoustic.AcousticPathLoss.html"><code>AcousticPathLoss</code></a> opt-in Lorentzian Doppler penalty
         (<code>1 / (1 + (Δf / B_coh)²)</code>).
       </div>
     </div>

.. raw:: html

   <template id="mpe-snippet">
     <div class="mpe-ini-box">
       <div class="mpe-ini-head">
         <button class="mpe-toggle" type="button" aria-expanded="false">Show omnetpp.ini</button>
         <button class="mpe-copy-btn" type="button">Copy snippet</button>
       </div>
       <pre class="mpe-ini-pre" hidden></pre>
     </div>
   </template>

   <script>
   (function() {
     const $ = id => document.getElementById(id);
     const snippets = {};
     document.querySelectorAll(".mpe-panel").forEach(panel => {
       const box = $("mpe-snippet").content.cloneNode(true);
       const code = box.querySelector("pre");
       const toggle = box.querySelector(".mpe-toggle");
       const button = box.querySelector(".mpe-copy-btn");
       code.id = panel.id + "-ini";
       toggle.setAttribute("aria-controls", code.id);
       toggle.addEventListener("click", () => {
         code.hidden = !code.hidden;
         toggle.setAttribute("aria-expanded", String(!code.hidden));
         toggle.textContent = code.hidden ? "Show omnetpp.ini" : "Hide omnetpp.ini";
       });
       snippets[panel.id.slice("mpe-panel-".length)] = code;
       button.addEventListener("click", async () => {
         try {
           await navigator.clipboard.writeText(code.textContent);
           button.textContent = "Copied!";
         } catch {
           button.textContent = "Copy failed";
         }
         setTimeout(() => { button.textContent = "Copy snippet"; }, 1400);
       });
       panel.appendChild(box);
     });

     // 1. Acoustic calculator (AcousticPathLoss.cc + AcousticBackgroundNoise.cc)
     const REF_POWER = 1e-12 / (1025 * 1500);
     function wenzPsd(fKHz, shipping, wind) {
       const logF = Math.log10(fKHz);
       const turb = 17 - 30 * logF;
       const ship = 40 + 20 * (shipping - 0.5) + 26 * logF - 60 * Math.log10(fKHz + 0.03);
       const waves = 50 + 7.5 * Math.sqrt(wind) + 20 * logF - 40 * Math.log10(fKHz + 0.4);
       const therm = -15 + 20 * logF;
       return REF_POWER * (Math.pow(10, turb / 10) + Math.pow(10, ship / 10)
         + Math.pow(10, waves / 10) + Math.pow(10, therm / 10));
     }

     function updateAcoustic() {
       const fKHz = parseFloat($("ac-freq").value);
       const dist = parseFloat($("ac-dist").value);
       const k = parseFloat($("ac-k").value);
       const ptxW = parseFloat($("ac-ptx").value);
       const bw = parseFloat($("ac-bw").value);
       const ship = parseFloat($("ac-ship").value);
       const wind = parseFloat($("ac-wind").value);

       $("ac-freq-val").textContent = fKHz.toFixed(1) + " kHz";
       $("ac-dist-val").textContent = dist.toFixed(0) + " m";
       $("ac-k-val").textContent = k.toFixed(2);
       $("ac-ptx-val").textContent = ptxW.toFixed(1) + " W";
       $("ac-bw-val").textContent = bw.toFixed(0) + " Hz";
       $("ac-ship-val").textContent = ship.toFixed(2);
       $("ac-wind-val").textContent = wind.toFixed(1) + " m/s";

       const f2 = fKHz * fKHz;
       const alphaKm = 0.11 / (1 + 1 / f2) + 44 / (1 + 4100 / f2) + 0.000275 * f2 + 0.003;
       const tlDb = (dist <= 1) ? 0 : (10 * k * Math.log10(dist) + (alphaKm / 1000) * (dist - 1));
       const ptxDbm = 10 * Math.log10(ptxW * 1000);
       const prxDbm = ptxDbm - tlDb;

       const lowerHz = fKHz * 1000 - bw / 2;
       const upperHz = fKHz * 1000 + bw / 2;
       // AcousticBackgroundNoise rejects a receiver band outside its spectrum.
       const validBand = lowerHz >= 1000 && upperHz <= 50000;
       $("ac-band-warning").hidden = validBand;
       $("mpe-panel-acoustic").querySelector(".mpe-copy-btn").disabled = !validBand;
       if (!validBand) {
         for (const id of ["alpha", "tl", "prx", "noise", "snr", "delay"])
           $("ac-out-" + id).textContent = "—";
         snippets.acoustic.textContent = "# Choose a listening band within 1–50 kHz.";
         return;
       }
       let noiseW = 0;
       for (let hz = lowerHz; hz < upperHz; hz += 10) {
         const binW = Math.min(10, upperHz - hz);
         noiseW += wenzPsd((hz + binW / 2) / 1000, ship, wind) * binW;
       }
       const noiseDbm = 10 * Math.log10(Math.max(noiseW, 1e-30) * 1000);
       const snrDb = prxDbm - noiseDbm;
       const delayMs = (dist / 1500) * 1000;

       $("ac-out-alpha").textContent = alphaKm.toFixed(3) + " dB/km";
       $("ac-out-tl").textContent = tlDb.toFixed(1) + " dB";
       $("ac-out-prx").textContent = prxDbm.toFixed(1) + " dBm";
       $("ac-out-noise").textContent = noiseDbm.toFixed(1) + " dBm";
       const snrEl = $("ac-out-snr");
       snrEl.textContent = snrDb.toFixed(1) + " dB";
       snrEl.className = "mpe-card-value " + (snrDb >= 10 ? "mpe-badge-ok" : (snrDb >= 0 ? "mpe-badge-warn" : "mpe-badge-bad"));
       $("ac-out-delay").textContent = delayMs >= 1000 ? (delayMs / 1000).toFixed(2) + " s" : delayMs.toFixed(1) + " ms";

       snippets.acoustic.textContent = [
         "# AcousticInterface on both nodes. Set the separation in the mobility model.",
         "*.acousticMedium.pathLoss.typename = \"AcousticPathLoss\"",
         "*.acousticMedium.pathLoss.spreadingFactor = " + k.toFixed(2),
         "*.acousticMedium.backgroundNoise.typename = \"AcousticBackgroundNoise\"",
         "*.acousticMedium.backgroundNoise.shippingActivity = " + ship.toFixed(2),
         "*.acousticMedium.backgroundNoise.windSpeed = " + wind.toFixed(1) + "mps",
         "**.wlan[0].radio.transmitter.analogModel.power = " + ptxW.toFixed(1) + "W",
         "# Example busy-channel threshold from showcases/acoustic. Check against band noise.",
         "**.wlan[0].radio.receiver.energyDetection = -50dBm",
         "**.wlan[0].centerFrequency = " + fKHz.toFixed(1) + "kHz",
         "**.wlan[0].bandwidth = " + bw.toFixed(0) + "Hz",
         "# At d = " + dist.toFixed(0) + " m: TL = " + tlDb.toFixed(1) + " dB, Prx = " + prxDbm.toFixed(1) + " dBm, SNR = " + snrDb.toFixed(1) + " dB"
       ].join("\n");
     }

     // 2. Optical calculator (OpticalPathLoss.cc)
     function updateOptical() {
       const dist = parseFloat($("op-dist").value);
       const ext = parseFloat($("op-ext").value);
       const beamDeg = parseFloat($("op-beam").value);
       const apArea = parseFloat($("op-ap").value);
       const ptxW = parseFloat($("op-ptx").value);
       const sensUw = parseFloat($("op-sens").value);

       $("op-dist-val").textContent = dist.toFixed(1) + " m";
       $("op-ext-val").textContent = ext.toFixed(2) + " /m";
       $("op-beam-val").textContent = beamDeg.toFixed(0) + " deg";
       $("op-ap-val").textContent = apArea.toFixed(3) + " m²";
       $("op-ptx-val").textContent = ptxW.toFixed(1) + " W";
       $("op-sens-val").textContent = sensUw.toFixed(0) + " uW";

       const beamRad = beamDeg * Math.PI / 180;
       const chord = 2 * Math.sin(beamRad / 2);
       const chordSq = chord * chord;
       const apRadius = Math.sqrt(apArea / Math.PI);
       const apRatio = apRadius / dist;
       const nearField = (dist < 5.0) || (apRatio > 0.01);
       const bl = Math.exp(-ext * dist);
       const projRatio = apRatio / Math.sqrt(chordSq);
       const gain = nearField ? 0 : Math.min(projRatio * projRatio, 1.0) * bl;
       const prxUw = ptxW * gain * 1e6;
       const marginDb = (prxUw > 0) ? 10 * Math.log10(prxUw / sensUw) : -Infinity;

       $("op-out-bl").textContent = bl.toExponential(2);
       $("op-out-gain").textContent = gain > 0 ? (10 * Math.log10(gain)).toFixed(1) + " dB" : "0 (N/A)";
       $("op-out-prx").textContent = nearField ? "0 uW" : (prxUw >= 1000 ? (prxUw / 1000).toFixed(2) + " mW" : prxUw.toFixed(2) + " uW");
       $("op-out-margin").textContent = Number.isFinite(marginDb) ? (marginDb >= 0 ? "+" : "") + marginDb.toFixed(1) + " dB" : "—";

       const stEl = $("op-out-status");
       if (nearField) {
         stEl.textContent = "NEAR_FIELD";
         stEl.className = "mpe-card-value mpe-badge-warn";
       } else if (prxUw >= sensUw) {
         stEl.textContent = "IN_DOMAIN (OK)";
         stEl.className = "mpe-card-value mpe-badge-ok";
       } else {
         stEl.textContent = "BELOW_SENS";
         stEl.className = "mpe-card-value mpe-badge-bad";
       }

       snippets.optical.textContent = [
         "# Underwater blue-green optical link (OpticalInterface + OpticalPathLoss)",
         "*.opticalMedium.pathLoss.beamHalfAngle = " + beamDeg.toFixed(0) + "deg",
         "*.opticalMedium.pathLoss.fieldOfViewHalfAngle = " + beamDeg.toFixed(0) + "deg",
         "*.opticalMedium.pathLoss.apertureArea = " + apArea.toFixed(3) + "m2",
         "*.opticalMedium.pathLoss.extinctionCoefficient = " + ext.toFixed(2) + "per_m",
         "*.opticalMedium.pathLoss.minimumDistance = 5m",
         "**.wlan[0].typename = \"OpticalInterface\"",
         "**.wlan[0].emittedPower = " + ptxW.toFixed(1) + "W",
         "**.wlan[0].sensitivity = " + sensUw.toFixed(0) + "uW",
         "# At d = " + dist.toFixed(1) + " m: status = " + stEl.textContent + ", Prx = " + $("op-out-prx").textContent
       ].join("\n");
     }

     // 3. DBR & Mobile AUV ranging
     function updateDbr() {
       const r = parseFloat($("dbr-r").value);
       const progInput = $("dbr-prog");
       progInput.max = String(r);
       let prog = parseFloat(progInput.value);
       if (prog > r) { prog = r; progInput.value = String(r); }
       const scale = $("dbr-delta");
       scale.max = String(Math.min(200, r));
       const delta = parseFloat(scale.value);
       const c = parseFloat($("dbr-c").value);
       const v = parseFloat($("auv-v").value);
       const dt = parseFloat($("auv-dt").value);

       $("dbr-r-val").textContent = r.toFixed(0) + " m";
       $("dbr-prog-val").textContent = prog.toFixed(0) + " m";
       $("dbr-delta-val").textContent = delta.toFixed(0) + " m";
       $("dbr-c-val").textContent = c.toFixed(0) + " m/s";
       $("auv-v-val").textContent = v.toFixed(1) + " m/s";
       $("auv-dt-val").textContent = dt.toFixed(1) + " s";

       const holdSec = (2 * r * (r - prog)) / (c * delta);
       const propMs = (r / c) * 1000;
       const travel = v * dt;
       const midpointDrift = 0.5 * travel;

       $("dbr-out-hold").textContent = prog === 0 ? "No relay" : holdSec >= 1 ? holdSec.toFixed(3) + " s" : (holdSec * 1000).toFixed(1) + " ms";
       $("dbr-out-prop").textContent = propMs.toFixed(1) + " ms";
       $("auv-out-travel").textContent = travel.toFixed(2) + " m";
       const driftEl = $("auv-out-drift");
       driftEl.textContent = midpointDrift.toFixed(2) + " m";

       snippets.dbr.textContent = [
         "# Timer parameters for an existing DBR network such as DbrDense",
         "**.app[0].dbrRangeMm = " + Math.round(r * 1000),
         "**.app[0].dbrDeltaMm = " + Math.round(delta * 1000),
         "**.app[0].dbrSoundSpeed = " + c.toFixed(0) + "mps",
         "# Progress " + prog + " m gives: " + $("dbr-out-hold").textContent,
         "# Separate motion example: " + v + " m/s over " + dt + " s, midpoint offset " + driftEl.textContent
       ].join("\n");
     }

     // 4. LEO VDE-SAT Pass & DTN Contacts
     function submissionLimit(duration, pacing) {
       // The pacing slider advances in tenths of a second. Count whole ticks.
       return Math.ceil(Math.round(duration * 10) / Math.round(pacing * 10));
     }

     function updateVdeSat() {
       const h = parseFloat($("sat-alt").value);
       const elDeg = parseFloat($("sat-el").value);
       const nSat = parseFloat($("sat-n").value);
       const pace = parseFloat($("sat-pace").value);
       const maxAge = parseFloat($("sat-age").value);

       $("sat-alt-val").textContent = h.toFixed(0) + " km";
       $("sat-el-val").textContent = elDeg.toFixed(0) + " deg";
       $("sat-n-val").textContent = nSat.toFixed(0);
       $("sat-pace-val").textContent = pace.toFixed(1) + " s";
       $("sat-age-val").textContent = maxAge.toFixed(0) + " s";

       const RE = 6371.0;
       const MU = 398600.4418;
       const C = 299792.458;
       const r = RE + h;
       const el = elDeg * Math.PI / 180;
       const periodSec = 2 * Math.PI * Math.sqrt(Math.pow(r, 3) / MU);
       const lambda = Math.acos((RE / r) * Math.cos(el)) - el;
       const slantMax = Math.sqrt(r * r - Math.pow(RE * Math.cos(el), 2)) - RE * Math.sin(el);
       const passSec = periodSec * (lambda / Math.PI);
       const gapSec = Math.max(0, (periodSec / nSat) - passSec);
       const dMinMs = (h / C) * 1000;
       const dMaxMs = (slantMax / C) * 1000;
       const contactSec = Math.round(passSec);
       const maxBundles = submissionLimit(contactSec, pace);

       $("sat-out-slant").textContent = slantMax.toFixed(0) + " km";
       $("sat-out-delay").textContent = dMinMs.toFixed(1) + "–" + dMaxMs.toFixed(1) + " ms";
       $("sat-out-pass").textContent = (passSec / 60).toFixed(1) + " min (" + passSec.toFixed(0) + " s)";
       $("sat-out-gap").textContent = (gapSec / 60).toFixed(1) + " min (" + gapSec.toFixed(0) + " s)";
       $("sat-out-cap").textContent = maxBundles.toLocaleString() + " submissions";
       const freshEl = $("sat-out-fresh");
       const remaining = maxAge - gapSec;
       freshEl.textContent = remaining > 0 ? remaining.toFixed(2) + " s left" : "Expired by next pass";
       freshEl.className = "mpe-card-value " + (remaining > 0 ? "mpe-badge-ok" : "mpe-badge-bad");

       snippets.vdesat.textContent = [
         "# BPv7 DTN contact pacing & freshness sized for LEO pass geometry",
         "*.buoy.app[1].typename = \"BundleUdpCla\"",
         "*.buoy.app[1].pacingSeconds = \"" + pace.toFixed(1) + "\"",
         "*.buoy.app[1].contacts = \"0 10.0 " + (10 + contactSec).toFixed(1) + "\"",
         "*.shore.app[1].typename = \"MarineDtnObservationSink\"",
         "*.shore.app[1].maxRecordAge = " + maxAge.toFixed(0) + "s",
         "# h = " + h.toFixed(0) + " km, el >= " + elDeg.toFixed(0) + " deg: contact " + contactSec + " s (" + maxBundles + " submissions max), gap ~ " + gapSec.toFixed(0) + " s"
       ].join("\n");
     }

     // 5. MAC Contention & Airtime
     function updateMac() {
       const n = parseInt($("mac-n").value, 10);
       const lenB = parseFloat($("mac-len").value);
       const rateKbps = parseFloat($("mac-rate").value);
       const distM = parseFloat($("mac-dist").value);
       const guardMs = parseFloat($("mac-guard").value);
       const lam = parseFloat($("mac-lam").value);

       $("mac-n-val").textContent = String(n);
       $("mac-len-val").textContent = lenB.toFixed(0) + " B";
       $("mac-rate-val").textContent = rateKbps.toFixed(0) + " kbps";
       $("mac-dist-val").textContent = distM.toFixed(0) + " m";
       $("mac-guard-val").textContent = guardMs.toFixed(0) + " ms";
       $("mac-lam-val").textContent = lam.toFixed(2) + " pkt/s";

       const txMs = (lenB * 8) / rateKbps;
       const propMs = (distM / 1500.0) * 1000.0;
       const G = n * lam * (txMs / 1000.0);
       const pColl = 1.0 - Math.exp(-2.0 * G);
       const famaSlotMs = propMs + 250 + guardMs;
       const spacingHz = 400;
       const pilotSpanHz = (n - 1) * spacingHz + 200;
       // Tone access checks the largest permitted packet, including the
       // 23-byte MAC header, 12-byte PHY header and 100 ms preamble.
       const mtu = Math.max(120, lenB);
       const maxTxMs = 100 + (mtu + 35) * 8 / rateKbps;
       const slotSec = Math.max(1, Math.ceil((maxTxMs + guardMs) / 250) / 4);

       $("mac-out-tx").textContent = txMs.toFixed(1) + " ms";
       $("mac-out-prop").textContent = propMs >= 1000 ? (propMs / 1000).toFixed(2) + " s" : propMs.toFixed(1) + " ms";
       const alohaEl = $("mac-out-aloha");
       alohaEl.textContent = (pColl * 100).toFixed(1) + "%";
       alohaEl.className = "mpe-card-value " + (pColl < 0.15 ? "mpe-badge-ok" : (pColl < 0.4 ? "mpe-badge-warn" : "mpe-badge-bad"));
       $("mac-out-fama").textContent = famaSlotMs >= 1000 ? (famaSlotMs / 1000).toFixed(2) + " s" : famaSlotMs.toFixed(0) + " ms";
       $("mac-out-pilots").textContent = n + " pilots (" + (pilotSpanHz / 1000).toFixed(1) + " kHz)";
       $("mac-out-cr").textContent = "105 ms";
       const warnings = [];
       if (guardMs < 205) warnings.push("Tone access needs a guard of at least 205 ms.");
       if (propMs > 100) warnings.push("Beyond 150 m at 1,500 m/s, a tone can arrive too late.");
       $("mac-warning").textContent = warnings.join(" ");
       $("mpe-panel-mac").querySelector(".mpe-copy-btn").disabled = warnings.length > 0;
       if (warnings.length) {
         snippets.mac.textContent = "# " + warnings.join(" ");
         return;
       }
       const nodes = n === 5 ? ["srcA", "srcB", "srcC", "relay", "buoy"] :
         Array.from({length: n}, (_, i) => "node[" + i + "]");

       snippets.mac.textContent = [
         "# T-Lohi orthogonal-pilot reservation MAC sized for N = " + n + " nodes",
         "**.wlan[0].typename = \"AcousticToneAccessInterface\"",
         "**.wlan[0].bitrate = " + Math.round(rateKbps * 1000) + "bps",
         "**.wlan[0].mac.mtu = " + mtu + "B",
         "**.wlan[0].mac.slotDuration = " + slotSec.toFixed(2) + "s",
         "**.wlan[0].mac.guard = " + Math.round(guardMs) + "ms",
         "**.wlan[0].tone.pilotCount = " + n,
         "**.wlan[0].tone.pilotBaseFrequency = 10000Hz",
         "**.wlan[0].tone.pilotSpacing = " + spacingHz + "Hz",
         "**.wlan[0].tone.pilotBandwidth = 200Hz",
         ...nodes.map((node, i) => "*." + node + ".wlan[0].tone.localPilotIndex = " + i),
         "# Pure ALOHA overlap probability = " + (pColl * 100).toFixed(1) + "%, FAMA min slot = " + famaSlotMs.toFixed(0) + " ms"
       ].join("\n");
     }

     // 6. Ocean SSP, Current Drift & Doppler
     function updateOcean() {
       const d = parseFloat($("oc-depth").value);
       const grad = parseFloat($("oc-grad").value);
       const u0 = parseFloat($("oc-curr").value);
       const decayD = parseFloat($("oc-decay").value);
       const vrad = parseFloat($("oc-vrad").value);
       const fcKHz = parseFloat($("oc-fc").value);
       const bCoh = parseFloat($("oc-bcoh").value);

       $("oc-depth-val").textContent = d.toFixed(0) + " m";
       $("oc-grad-val").textContent = grad.toFixed(2) + " /s";
       $("oc-curr-val").textContent = u0.toFixed(2) + " m/s";
       $("oc-decay-val").textContent = decayD.toFixed(0) + " m";
       $("oc-vrad-val").textContent = vrad.toFixed(1) + " m/s";
       $("oc-fc-val").textContent = fcKHz.toFixed(1) + " kHz";
       $("oc-bcoh-val").textContent = bCoh.toFixed(0) + " Hz";

       const cLin = Math.max(1400.0, 1520.0 + grad * d);
       const zTilde = 2.0 * (d - 1300.0) / 1300.0;
       const cMunk = Math.max(1400.0, 1492.0 * (1.0 + 0.00737 * (zTilde + Math.exp(-zTilde) - 1.0)));
       const uDepth = u0 * Math.exp(-d / decayD);
       const dfHz = (fcKHz * 1000.0) * vrad / cLin;
       const gain = 1.0 / (1.0 + Math.pow(dfHz / bCoh, 2));
       const penDb = -10.0 * Math.log10(gain);

       $("oc-out-lin").textContent = cLin.toFixed(1) + " m/s";
       $("oc-out-munk").textContent = cMunk.toFixed(1) + " m/s";
       $("oc-out-curr").textContent = uDepth.toFixed(3) + " m/s";
       $("oc-out-df").textContent = dfHz.toFixed(1) + " Hz";
       const penEl = $("oc-out-pen");
       penEl.textContent = "-" + penDb.toFixed(2) + " dB";
       penEl.className = "mpe-card-value " + (penDb < 1.0 ? "mpe-badge-ok" : (penDb <= 3.5 ? "mpe-badge-warn" : "mpe-badge-bad"));

       snippets.ocean.textContent = [
         "# Depth-dependent SSP, Ekman ocean current drift, and opt-in Doppler SNR penalty",
         "*.acousticMedium.propagation.typename = \"AcousticSspPropagation\"",
         "*.acousticMedium.propagation.profile = \"linear\"",
         "*.acousticMedium.propagation.propagationSpeed = 1520mps",
         "*.acousticMedium.propagation.soundSpeedGradient = " + grad.toFixed(2),
         "*.acousticMedium.pathLoss.enableDopplerPenalty = true",
         "*.acousticMedium.pathLoss.dopplerCoherenceBandwidth = " + bCoh.toFixed(0) + "Hz",
         "*.auv.mobility.typename = \"OceanCurrentMobility\"",
         "*.auv.mobility.surfaceCurrentX = " + u0.toFixed(2) + "mps",
         "*.auv.mobility.currentDecayDepth = " + decayD.toFixed(0) + "m",
         "# At d = " + d.toFixed(0) + " m: c_lin = " + cLin.toFixed(1) + " m/s, u(d) = " + uDepth.toFixed(3) + " m/s, Δf = " + dfHz.toFixed(1) + " Hz (-" + penDb.toFixed(2) + " dB)"
       ].join("\n");
     }

     ["ac-freq", "ac-dist", "ac-k", "ac-ptx", "ac-bw", "ac-ship", "ac-wind"].forEach(id => {
       $(id).addEventListener("input", updateAcoustic);
     });
     ["op-dist", "op-ext", "op-beam", "op-ap", "op-ptx", "op-sens"].forEach(id => {
       $(id).addEventListener("input", updateOptical);
     });
     ["dbr-r", "dbr-prog", "dbr-delta", "dbr-c", "auv-v", "auv-dt"].forEach(id => {
       $(id).addEventListener("input", updateDbr);
     });
     ["sat-alt", "sat-el", "sat-n", "sat-pace", "sat-age"].forEach(id => {
       $(id).addEventListener("input", updateVdeSat);
     });
     ["mac-n", "mac-len", "mac-rate", "mac-dist", "mac-guard", "mac-lam"].forEach(id => {
       $(id).addEventListener("input", updateMac);
     });
     ["oc-depth", "oc-grad", "oc-curr", "oc-decay", "oc-vrad", "oc-fc", "oc-bcoh"].forEach(id => {
       $(id).addEventListener("input", updateOcean);
     });

     updateAcoustic();
     updateOptical();
     updateDbr();
     updateVdeSat();
     updateMac();
     updateOcean();
   })();
   </script>

.. _maritime-explorer-echo:

7. Can a second path make the signal weaker?
--------------------------------------------

A receiver can hear a direct wave and a delayed reflection of the same
transmission. Their pressure amplitudes add with a phase difference. At some
frequencies the reflection reinforces the direct wave, while at others it
partly cancels it. Power therefore need not increase when another path exists.

Two instruments hang at equal depth, 150 m apart. The sea surface
returns an inverted copy of the signal. Start at 10 m depth with
the echo at half the direct pressure amplitude, as in
:doc:`/doc/src/users-guide/multipath`. The curve gives power at
each frequency relative to the direct path alone. The dashed line
marks a ratio of one.

.. raw:: html

   <div class="mpe-panel" id="echo-panel">
     <div class="mpe-grid">
       <div class="mpe-control">
         <label for="echo-depth">Depth of both instruments <span id="echo-depth-val" class="mpe-val"></span></label>
         <input type="range" id="echo-depth" min="2" max="25" step="0.5" value="10">
       </div>
       <div class="mpe-control">
         <label for="echo-ratio">Echo / direct pressure <span id="echo-ratio-val" class="mpe-val"></span></label>
         <input type="range" id="echo-ratio" min="0" max="1" step="0.05" value="0.5">
       </div>
     </div>
     <svg viewBox="0 0 640 258" role="img" aria-labelledby="echo-title echo-desc" style="width:100%;display:block">
       <title id="echo-title">Received power relative to the direct path alone</title>
       <desc id="echo-desc"></desc>
       <g stroke="currentColor" opacity=".25"><path d="M47 24H617M47 112H617M47 200H617"/></g>
       <path d="M47 156H617" stroke="currentColor" stroke-dasharray="6 4" stroke-width="2"/>
       <g font-size="16" fill="currentColor" text-anchor="middle">
         <text x="26" y="30">4</text><text x="26" y="118">2</text>
         <text x="26" y="162">1</text><text x="26" y="206">0</text>
         <text x="47" y="223">10</text><text x="161" y="223">10.5</text>
         <text x="275" y="223">11</text><text x="389" y="223">11.5</text>
         <text x="503" y="223">12</text><text x="617" y="223">12.5</text>
         <text x="332" y="248">Frequency (kHz)</text>
         <text x="47" y="17" text-anchor="start">Power ratio</text>
       </g>
       <polyline id="echo-curve" fill="none" stroke="var(--color-brand-content)" stroke-width="3"/>
     </svg>
     <div class="mpe-results" aria-live="polite">
       <div class="mpe-card">
         <div class="mpe-card-label">Excess travel time</div>
         <div id="echo-delay" class="mpe-card-value"></div>
       </div>
       <div class="mpe-card">
         <div class="mpe-card-label">Spacing of minima</div>
         <div id="echo-period" class="mpe-card-value"></div>
       </div>
       <div class="mpe-card">
         <div class="mpe-card-label">Power ratio at 12 kHz</div>
         <div id="echo-power" class="mpe-card-value"></div>
       </div>
     </div>
   </div>
   <script>
   (() => {
     const get = name => document.getElementById("echo-" + name);
     function drawEcho() {
       const depth = get("depth").valueAsNumber;
       const ratio = get("ratio").valueAsNumber;
       const delay = (Math.hypot(150, 2 * depth) - 150) / 1500;
       const power = hz => 1 + ratio ** 2 - 2 * ratio * Math.cos(2 * Math.PI * hz * delay);
       get("depth-val").textContent = depth.toFixed(1) + " m";
       get("ratio-val").textContent = ratio.toFixed(2);
       get("delay").textContent = (1000 * delay).toFixed(3) + " ms";
       get("period").textContent = ratio ? Math.round(1 / delay) + " Hz" : "No minima";
       get("power").textContent = power(12000).toFixed(3);
       get("curve").setAttribute("points", Array.from({length: 571}, (_, i) =>
         (47 + i) + "," + (200 - 44 * power(10000 + 2500 * i / 570)).toFixed(2)
       ).join(" "));
       get("desc").textContent = ratio ?
         "Across 10 to 12.5 kHz the two paths create a ripple with a period of " + get("period").textContent + "." :
         "The power ratio is one at every frequency.";
     }
     get("panel").addEventListener("input", drawEcho);
     drawEcho();
   })();
   </script>

**Lower both instruments to 20 m.** The direct path stays at 150 m,
but the reflected path has farther to travel. The echo now trails by
about 3.49 ms. The minima move closer together, to about 286 Hz apart.
What happens to the power at 12 kHz on the way down?

**Turn the echo down to zero.** The curve becomes flat at one.
The geometry still predicts an extra travel time, but the second
path contributes no energy. Changing depth alone now has no effect
on this graph.

This calculation adds two pressure waves coherently. It assumes
a flat surface, a fixed amplitude ratio and a uniform speed of
1,500 m/s. It omits absorption, noise and receiver processing.
The :doc:`BELLHOP example </showcases/underwater/bellhop/doc/index>`
shows what a packet simulation can use from a ray calculation.

Test a prediction
-----------------

* Compare the first calculator with the :doc:`tutorial <index>` and
  explain why the packet arrives later than the wavefront.
* Take a :doc:`lab <labs>` from prediction through measurement, or
  use the :doc:`learning map <learning-map>` to choose a model.
