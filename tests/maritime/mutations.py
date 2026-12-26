"""Inject one fault at a time into a private copy of a built ARDORA tree."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
GATEWAY = "protocol/maritime/MarineVdeTerGateway"
RETUNE = "protocol/ais/M13716AisGmskRetune"
# Require a specific failure. A compile error or a crashed simulator is inconclusive.
FAULTS = [
    ("deadline", "linklayer/janus/JanusMac.cc", "transmission->getStartTime() + singleRepeat->schedule.interval;",
     "transmission->getStartTime() + singleRepeat->schedule.interval + SimTime(1, SIMTIME_NS);",
     "protocol/janus/JanusScheduledService", "departures == std::vector<simtime_t>(times)"),
    ("peak", "physicallayer/wireless/vdes/VdeSatBulletinDetector.cc", "score > best[code]",
     "score >= best[code]", "unit/VdeSatBulletinDetector_1", "Wrong per-code winner"),
    ("payload", "linklayer/vdes/ter/VdeSocket.cc", "request->setPayload(i, payload[i]);",
     "request->setPayload(i, payload[i] ^ (i == 0));", GATEWAY, "Observation bytes differ"),
    ("ack", "linklayer/vdes/ter/VdeTerShortAccess.cc", "expired(request) ? VDE_EXPIRED : VDE_NO_ACK",
     "expired(request) ? VDE_EXPIRED : VDE_SUCCESS", GATEWAY, "Reverse ACK loss failed"),
    ("counter", "applications/ais/AisNmeaRecorder.cc", 'recordScalar("unsupportedBandReports", unsupportedBandReports);',
     'recordScalar("unsupportedBandReports", unsupportedBandReports * 10);', RETUNE, "Expected one unsupported-band report"),
]

# Keep the original five checks inexpensive. The extended campaign also
# exercises the boundary, recovery and multi-ship fixtures in both builds.
AIS_MAC = "linklayer/ais/AisMac.cc"
SENSE = "protocol/ais/M13716AisClassBCsThreshold"
LOCAL = "protocol/ais/M13716AisLocalReservations"
FLEET = "protocol/ais/AisFleetContention"
OBSERVE = "observe(message, channel, timing->getStartTime());"
OBSERVATION_GATEWAY = "applications/maritime/MarineObservationGateway.cc"
QUEUE = "module/MarineGatewayQueue_1"
DTN_GATEWAY = "applications/maritimedtnvde/MarineDtnMultiBearerGateway.cc"
RECOVERY = "protocol/maritime/MarineDtnGateway"
FLEET_LOAD = "protocol/vdes/VdesFleetLoad"
SHORT_ACCESS = "linklayer/vdes/ter/VdeTerShortAccess.cc"
EXTENDED_FAULTS = [
    ("optical-extinction", "physicallayer/wireless/optical/OpticalPathLoss.cc",
     "std::exp(-extinctionCoefficient * distance)", "std::exp(-extinctionCoefficient)",
     "unit/OpticalPathLoss_1", "std::abs(actual - expected) <= std::abs(expected) * 1e-8"),
    ("ack-expiry", "linklayer/vdes/ter/VdeTerShortAccess.cc", "simTime() > pending.request.expiry",
     "simTime() >= pending.request.expiry", "protocol/vdes/M20922VdeTerShortAckWindow",
     "Incorrect short-data outcome or completion time at ACK deadline"),
    ("power-equality", AIS_MAC, "measured > threshold", "measured >= threshold",
     SENSE, "busy[0] == int(blocked)"),
    ("noise-expiry", AIS_MAC, "samples.front().end <= now - SimTime(60)",
     "samples.front().end < now - SimTime(60)", SENSE, "busy[0] == int(blocked)"),
    ("sense-start", AIS_MAC, "atSlot(pendingSlot) + SimTime(833, SIMTIME_US);",
     "atSlot(pendingSlot) + SimTime(833, SIMTIME_US) + SimTime::fromRaw(1);", SENSE, "busy[0] == int(blocked)"),
    # Only ship 0 hears the eighth reservation in the selective visibility run.
    ("shared-reservation", AIS_MAC, OBSERVE, OBSERVE + """
        if (message->getMmsi() == 250000008 && getParentModule()->getIndex() == 0) {
            auto sibling = getParentModule()->getParentModule()->getSubmodule("ship", 1);
            check_and_cast<AisMac *>(sibling->getSubmodule("mac"))->observe(message, channel, timing->getStartTime());
        }""", LOCAL, "choice->priorities == expected"),
    ("ignored-reservation", AIS_MAC, OBSERVE, "if (message->getMmsi() != 250000008) " + OBSERVE,
     LOCAL, "choice->priorities == expected"),
    ("missing-rejection", AIS_MAC, "emit(frameRejectedSignal, intval_t(0));",
     'if (!getParentModule()->isName("shore")) emit(frameRejectedSignal, intval_t(0));',
     FLEET, "errors == expectedErrors && rejected == lost"),
    ("missing-delivery", "applications/ais/AisReporting.cc", "emit(reportReceivedSignal, packet);",
     'if (!getParentModule()->isName("shore") || packet->peekAtFront<AisMessage>()->getMmsi() == 244001001) '
     'emit(reportReceivedSignal, packet);', FLEET, "received == expected"),
    ("queue-arrival", OBSERVATION_GATEWAY, "now - creationTime >= maxRecordAge",
     "now - creationTime + SimTime::fromRaw(1) >= maxRecordAge", QUEUE, 'totals["ingress"] == 5'),
    ("queue-service", OBSERVATION_GATEWAY, "*it->deadline <= simTime()",
     "*it->deadline <= simTime() + SimTime(1, SIMTIME_NS)", QUEUE, "queueExpiries.empty()"),
    ("bundle-lifetime", DTN_GATEWAY, "request->setLifetimeMs(lifetimeMs);",
     "request->setLifetimeMs(lastRequestId > 1 ? 3499 : lifetimeMs);", RECOVERY, "bundle.primary.lifetimeMs =="),
    ("missing-refusal", DTN_GATEWAY, "emitBearerCompletion(marineobservation::BearerId::DTN, pending.observationSource",
     "if (result.getOutcome() != BUNDLE_FULL) emitBearerCompletion(marineobservation::BearerId::DTN, pending.observationSource",
     RECOVERY, "pending.empty()"),
    ("concurrent-admission", DTN_GATEWAY, "if (dtnPending || record.data->getChunkLength()",
     "if (record.data->getChunkLength()", RECOVERY, "event.bearer =="),
    ("bundle-payload", DTN_GATEWAY, "request->setAdu(i, bytes[i]);",
     "request->setAdu(i, bytes[i] ^ (i + 1 == bytes.size() && lastRequestId > 1));", RECOVERY, "it != generated.end()"),
    ("ais-allowance", AIS_MAC, "allowanceUsed + span <= 20", "allowanceUsed + span <= 19",
     FLEET_LOAD, "transmitted == 20"),
    ("vde-limit", SHORT_ACCESS, "used < static_cast<unsigned>(getShortDataLimit(map))",
     "used <= static_cast<unsigned>(getShortDataLimit(map))", FLEET_LOAD, "used.second"),
    ("vde-sink", "linklayer/vdes/ter/VdeSocket.cc", "callback->shortDataReceived(*packet->peekAtFront<VdeTerShortData>());",
     "if (simTime() < 180 || simTime() >= 420 || packet->peekAtFront<VdeTerShortData>()->getSourceId() != 244001003) "
     "callback->shortDataReceived(*packet->peekAtFront<VdeTerShortData>());", FLEET_LOAD, "unexpected shore result in slot"),
    # Deny every fifth frame only while ship 2 has a backlog. A blanket
    # restriction would also disturb the sparse control traffic.
    ("vde-bias", SHORT_ACCESS, "return used < static_cast<unsigned>(getShortDataLimit(map));",
     "return !(shortQueue.size() > 1 && stationId == 244001003 && simTime() >= 180 && simTime() < 420 && frame % 5 == 0) "
     "&& used < static_cast<unsigned>(getShortDataLimit(map));", FLEET_LOAD, "5 * least >= 4 * most"),
]


def run(root, mode, fixture, log, diagnostic=None):
    path = ROOT / "tests" / (fixture + ".test")
    env = dict(os.environ, MODE=mode, ARDORA_ROOT=str(root))
    with log.open("w") as stream:
        result = subprocess.run([root / "tests/run-test", path], env=env, stdout=stream, stderr=subprocess.STDOUT)
    output = log.read_text()
    if diagnostic is None:
        if result.returncode or f"*** {path.name}: PASS" not in output or "SKIPPED: 0" not in output:
            raise RuntimeError(f"Control did not pass, see {log}")
    else:
        # OMNeT++ classifies a post-run comparison failure as ERROR.
        verdict = "ERROR" if fixture == RETUNE else "FAIL"
        if result.returncode != 1 or diagnostic not in output or f"Aggregate result: {verdict}" not in output:
            raise RuntimeError(f"Fault survived or failed unexpectedly, see {log}")
    print(f"{mode} {log.stem} {'detected' if diagnostic else 'passed'}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=["debug", "release"], required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--extended", action="store_true",
                        help="also check optical gain, deadlines, AIS visibility, fleet reception and gateway recovery")
    args = parser.parse_args()
    if os.environ.get("ARDORA_ROOT") != str(ROOT):
        parser.error("Source this checkout's setenv first")
    mode = args.mode
    output = args.output.resolve()
    if output.is_relative_to(ROOT / "src") or output.is_relative_to(ROOT / "out"):
        parser.error("Choose an output outside src and out so the private build cannot copy itself")
    output.mkdir(parents=True)
    # Copy ordinary files, including generated headers and the existing object
    # cache. Incremental builds and hard-linked library targets stay private.
    with tempfile.TemporaryDirectory(dir=output) as temp:
        tree = Path(temp) / ROOT.name
        tree.mkdir()
        # Compiler dependency records may refer to a sibling INET checkout.
        inet = Path(os.environ["INET_ROOT"])
        if inet.parent == ROOT.parent:
            (tree.parent / inet.name).symlink_to(inet)
        for folder in ("examples", "showcases", "tutorials", "tests/validation"):
            (tree / folder).parent.mkdir(exist_ok=True)
            (tree / folder).symlink_to(ROOT / folder)
        for file in ("bin/ardora", ".nedfolders", "tests/run-test"):
            (tree / file).parent.mkdir(exist_ok=True)
            shutil.copy2(ROOT / file, tree / file)
        shutil.copytree(ROOT / "src", tree / "src", ignore=shutil.ignore_patterns("*.so", "*.profraw"))
        for cache in (ROOT / "out").glob(f"*-{mode}/src"):
            shutil.copytree(cache, tree / cache.relative_to(ROOT))

        def build(name):
            with (output / f"{name}.build").open("w") as stream:
                subprocess.run(["make", "-C", tree / "src", "-j4", f"MODE={mode}"],
                               check=True, stdout=stream, stderr=subprocess.STDOUT)

        faults = FAULTS + EXTENDED_FAULTS if args.extended else FAULTS
        build("control")
        for fixture in dict.fromkeys(row[4] for row in faults):
            run(tree, mode, fixture, output / f"{Path(fixture).name}.log")
        for name, file, before, after, fixture, diagnostic in faults:
            source = tree / "src/ardora" / file
            original = source.read_text()
            if original.count(before) != 1:
                raise ValueError(f"{name} requires exactly one match in {file}")
            source.write_text(original.replace(before, after))
            build(name)
            run(tree, mode, fixture, output / f"{name}.log", diagnostic)
            # Writing the original back invalidates this fault's objects for
            # the next incremental build.
            source.write_text(original)


if __name__ == "__main__":
    main()
