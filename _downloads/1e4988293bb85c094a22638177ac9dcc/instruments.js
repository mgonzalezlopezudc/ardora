(function() {
  const $ = id => document.getElementById(id);
  if (!document.querySelector(".mpe-panel")) return;
  const snippets = {};
  const snippet = document.createElement("template");
  snippet.innerHTML = `
  <div class="mpe-ini-box">
    <div class="mpe-ini-head">
      <button class="mpe-toggle" type="button" aria-expanded="false">Show omnetpp.ini</button>
      <button class="mpe-copy-btn" type="button">Copy snippet</button>
    </div>
    <pre class="mpe-ini-pre" hidden></pre>
  </div>
`;
  document.querySelectorAll("[id^=mpe-panel-]").forEach(panel => {
    const box = snippet.content.cloneNode(true);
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
    const change = (-penDb).toFixed(2).replace(/^-0\.00$/, "0.00") + " dB";

    $("oc-out-lin").textContent = cLin.toFixed(1) + " m/s";
    $("oc-out-munk").textContent = cMunk.toFixed(1) + " m/s";
    $("oc-out-curr").textContent = uDepth.toFixed(3) + " m/s";
    $("oc-out-df").textContent = dfHz.toFixed(1) + " Hz";
    const penEl = $("oc-out-pen");
    penEl.textContent = change;
    penEl.className = "mpe-card-value " + (penDb < 1.0 ? "mpe-badge-ok" : (penDb <= 3.5 ? "mpe-badge-warn" : "mpe-badge-bad"));

    snippets.ocean.textContent = [
      "# Linear sound-speed profile, current and optional Doppler loss",
      "*.acousticMedium.propagation.typename = \"AcousticSspPropagation\"",
      "*.acousticMedium.propagation.profile = \"linear\"",
      "*.acousticMedium.propagation.propagationSpeed = 1520mps",
      "*.acousticMedium.propagation.soundSpeedGradient = " + grad.toFixed(2),
      "*.acousticMedium.pathLoss.enableDopplerPenalty = true",
      "*.acousticMedium.pathLoss.dopplerCoherenceBandwidth = " + bCoh.toFixed(0) + "Hz",
      "*.auv.mobility.typename = \"OceanCurrentMobility\"",
      "*.auv.mobility.surfaceCurrentX = " + u0.toFixed(2) + "mps",
      "*.auv.mobility.currentDecayDepth = " + decayD.toFixed(0) + "m",
      "# Set the depth, carrier and relative motion separately in your scenario.",
      "# Panel estimate at " + d.toFixed(0) + " m using " + cLin.toFixed(1) + " m/s, " + fcKHz.toFixed(1) + " kHz and " + vrad.toFixed(1) + " m/s radial velocity",
      "# Shift " + dfHz.toFixed(1) + " Hz, SNR change " + change
    ].join("\n");
  }

  // The explorer contains every panel. A chapter only loads its own.
  function bind(id, update) {
    const panel = $(id);
    if (!panel) return;
    panel.addEventListener("input", update);
    update();
  }

  const get = name => $("echo-" + name);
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
  bind("mpe-panel-acoustic", updateAcoustic);
  bind("mpe-panel-optical", updateOptical);
  bind("mpe-panel-dbr", updateDbr);
  bind("mpe-panel-vdesat", updateVdeSat);
  bind("mpe-panel-mac", updateMac);
  bind("mpe-panel-ocean", updateOcean);
  bind("echo-panel", drawEcho);

  function interval(track, start, end, duration) {
    const bar = document.createElement("span");
    bar.style.left = 100 * start / duration + "%";
    bar.style.width = 100 * (end - start) / duration + "%";
    track.appendChild(bar);
  }

  bind("contact-panel", () => {
    const duration = $("contact-length").valueAsNumber;
    const spacing = $("contact-pace").valueAsNumber;
    $("contact-length-val").textContent = duration + " s";
    $("contact-pace-val").textContent = spacing + " s";
    const track = $("contact-track");
    track.replaceChildren();
    interval(track, 0, duration, 10);
    const count = Math.min(5, submissionLimit(duration, spacing));
    const starts = [];
    for (let i = 0; i < count; i++) {
      const t = i * spacing;
      starts.push(10 + t);
      interval(track, t, t, 10);
    }
    $("contact-report").textContent = "Starts at " + starts.join(", ") +
      " s. The window closes at " + (10 + duration) + " s. Records left in the queue: " + (5 - count) + ".";
  });

  // Use integer milliseconds from the printed log, including the watch boundary.
  bind("freshness-panel", () => {
    const limit = $("fresh-limit").valueAsNumber;
    $("fresh-limit-val").textContent = limit + " s";
    const samples = [1000, 6000, 11000];
    const watch = 36000;
    const seconds = ms => (ms / 1000).toFixed(3);
    function display(path, arrivals) {
      const track = $(path + "-track");
      track.replaceChildren();
      const periods = [];
      let timely = 0;
      arrivals.forEach((start, i) => {
        const end = Math.min(samples[i] + limit * 1000, watch);
        if (start > end) return;
        // The display accepts equality, but a single instant has no duration.
        timely++;
        if (start === end) return;
        const last = periods[periods.length - 1];
        if (last && last[1] >= start) last[1] = Math.max(last[1], end);
        else periods.push([start, end]);
      });
      let total = 0;
      const spans = periods.map(([start, end]) => {
        interval(track, start, end, watch);
        total += end - start;
        return seconds(start) + "–" + seconds(end) + " s";
      });
      $(path + "-report").textContent = seconds(total) + " s fresh. " + timely +
        " of 3 readings timely. " + spans.join(", ");
    }
    display("cable", [8000, 9000, 11976]);
    display("radio", [12826, 15706, 17306]);
  });
})();
