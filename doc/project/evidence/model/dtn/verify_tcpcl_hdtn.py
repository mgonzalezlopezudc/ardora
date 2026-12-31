# SPDX-License-Identifier: LGPL-3.0-or-later

"""Exercise ARDORA's active cleartext TCPCLv4 endpoint against NASA HDTN v3.0.0."""

import argparse
import json
import os
import re
import signal
import socket
import subprocess
import tempfile
import time
from pathlib import Path

from verify_tcpcl_tls_peer import CLA, FIXTURE, ROOT, build_relay, expected_bundle, read_scalars


WORK_ROOT = ROOT / "out" / "tcpcl-hdtn"
AGENT = "InteropFixture.node.app[0].agent"
BUNDLE_BYTES = len(expected_bundle())
PAYLOAD_BYTES = 32


def wait_for_sink(sink, log, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if sink.poll() is not None:
            raise RuntimeError(f"HDTN exited during startup with status {sink.returncode}")
        if "Up and running" in log.read_text(errors="replace"):
            return
        time.sleep(0.02)
    raise RuntimeError("HDTN did not report readiness")


def check_scalars(path, segment_count):
    observed = read_scalars(path)
    expected = {
        (AGENT, "accepted"): 1,
        (CLA, "started"): 1,
        (CLA, "terminated"): 1,
        (CLA, "sentSegments"): segment_count,
        (CLA, "acknowledged"): 1,
        (CLA, "failed"): 0,
        (CLA, "rejected"): 0,
        (CLA, "tlsHandshakes"): 0,
        (CLA, "received"): 0,
    }
    for key, value in expected.items():
        if observed.get(key) != value:
            raise RuntimeError(f"{'.'.join(key)} expected {value}, got {observed.get(key)}")
    if observed.get((CLA, "interrupted"), 0):
        raise RuntimeError("ARDORA reported an interrupted transfer")


def check_sink(path, delivered):
    log = path.read_text(errors="replace")
    expected = {
        "m_totalBundlesVersion6Rx": 0,
        "m_totalBundlesVersion7Rx": int(delivered),
        "totalPayloadBytesRx": PAYLOAD_BYTES if delivered else 0,
        "totalBundleBytesRx": BUNDLE_BYTES if delivered else 0,
    }
    for name, value in expected.items():
        counters = re.findall(rf"\b{name}: (\d+)$", log, re.MULTILINE)
        if not counters or any(int(counter) != value for counter in counters):
            raise RuntimeError(f"HDTN {name} expected {value}, got {counters}")
    summary = f"{int(delivered)},0,{int(delivered)},{expected['totalPayloadBytesRx']}"
    if not re.search(rf"Rx Count, Duplicate Count, Total Count, Total bytes Rx\n[^\n]*\]: {summary}$",
                     log, re.MULTILINE):
        raise RuntimeError(f"HDTN application delivery summary did not match {summary}")
    for message in ("received valid SessionInit from remote with EID ipn:10.0",
                    "remote has requested session termination", "Exited cleanly"):
        if message not in log:
            raise RuntimeError(f"HDTN did not report {message!r}")
    if "tcpclv4 using secure protocol:" in log:
        raise RuntimeError("HDTN reported a TLS session in the cleartext test")
    wrong_destination = "bundle received has a destination that doesn't match my eid" in log
    if wrong_destination != (not delivered):
        raise RuntimeError("Unexpected HDTN destination check result")


def run_case(directory, binary, fixture, sink_binary, mru, paced, delivered, timeout):
    directory.mkdir()
    # v3.0.0 requires an explicit boundPort. Let the OS choose it, then
    # release the reservation so the HDTN induct can bind that port.
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        port = reservation.getsockname()[1]
        config = {
            "inductConfigName": "ardora-loopback",
            "inductVector": [{
                "name": "tcpcl_bpsink",
                "convergenceLayer": "tcpcl_v4",
                "boundPort": port,
                "numRxCircularBufferElements": 200,
                "numRxCircularBufferBytesPerElement": 20000,
                "keepAliveIntervalSeconds": 0,
                "tcpclV4MyMaxRxSegmentSizeBytes": mru,
                "tlsIsRequired": False,
                "certificatePemFile": "",
                "privateKeyPemFile": "",
                "diffieHellmanParametersPemFile": "",
            }],
        }
        (directory / "induct.json").write_text(json.dumps(config, indent=2) + "\n")

    command = [*binary, "-u", "Cmdenv", "-n", str(fixture), "-f", str(fixture / "omnetpp.ini"),
               "-c", "Active", "--cmdenv-express-mode=true", "--output-scalar-file=result.sca",
               "--*.node.app[0].cla.requireTls=false", f"--*.relay.app[0].port={port}"]
    if paced:
        command.extend(["--*.node.app[0].cla.segmentWriteSize=11B",
                        "--*.node.app[0].cla.segmentWriteInterval=1ms"])

    log_path = directory / "hdtn.log"
    sink_eid = "ipn:11.1" if delivered else "ipn:11.2"
    sink_command = [str(sink_binary), "--inducts-config-file=induct.json", f"--my-uri-eid={sink_eid}"]
    (directory / "commands.json").write_text(json.dumps([sink_command, command], indent=2) + "\n")
    with log_path.open("w") as log, (directory / "simulation.log").open("w") as simulation_log:
        sink = subprocess.Popen(sink_command, cwd=directory, stdout=log, stderr=subprocess.STDOUT)
        try:
            wait_for_sink(sink, log_path, timeout)
            subprocess.run(command, cwd=directory, stdout=simulation_log, stderr=subprocess.STDOUT,
                           check=True, timeout=timeout)
            if sink.poll() is not None:
                raise RuntimeError(f"HDTN exited during the exchange with status {sink.returncode}")
            # HDTN prints final application statistics on SIGINT.
            sink.send_signal(signal.SIGINT)
            if sink.wait(timeout=timeout) != 0:
                raise RuntimeError(f"HDTN shutdown exited with status {sink.returncode}")
        finally:
            if sink.poll() is None:
                sink.kill()
                sink.wait()

    segment_count = (BUNDLE_BYTES + mru - 1) // mru
    check_scalars(directory / "result.sca", segment_count)
    check_sink(log_path, delivered)
    print(f"{directory.name}: {segment_count} segments, one acknowledged transfer, "
          f"{int(delivered)} HDTN application deliveries", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--hdtn-sink", type=Path, required=True, help="path to v3.0.0 bpsink-async")
    parser.add_argument("--timeout", type=int, default=20, metavar="SECONDS",
                        help="wall-time limit for each startup, simulation or shutdown")
    args = parser.parse_args()
    sink_binary = args.hdtn_sink.resolve()
    if not sink_binary.is_file() or not os.access(sink_binary, os.X_OK):
        parser.error(f"HDTN sink is missing or is not executable: {sink_binary}")
    if args.timeout <= 0:
        parser.error("--timeout must be positive")
    if os.environ.get("ARDORA_ROOT") != str(ROOT):
        parser.error("source ./setenv from this checkout before running the probe")

    WORK_ROOT.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix=f"{args.mode}-", dir=WORK_ROOT))
    os.environ["TMPDIR"] = str(work)
    print(f"Retaining artifacts in {work}", flush=True)
    binary = build_relay(work, args.mode)
    fixture = work / FIXTURE.stem.replace("-", "_")
    cases = (
        ("unpaced-mru32", 32, False, True),
        ("paced-mru32", 32, True, True),
        ("unpaced-mru16", 16, False, True),
        ("paced-mru16", 16, True, True),
        ("unpaced-mru32-wrong-service", 32, False, False),
    )
    for name, mru, paced, delivered in cases:
        directory = work / name
        try:
            run_case(directory, binary, fixture, sink_binary, mru, paced, delivered, args.timeout)
        except (OSError, RuntimeError, subprocess.SubprocessError) as error:
            parser.exit(1, f"{directory}: {error}\n")


if __name__ == "__main__":
    main()
