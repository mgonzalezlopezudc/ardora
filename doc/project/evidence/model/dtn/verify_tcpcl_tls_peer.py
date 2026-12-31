# SPDX-License-Identifier: LGPL-3.0-or-later

"""Exercise production ARDORA TCPCLv4 against an independent Python TLS wire peer."""

import argparse
import os
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from cryptography import x509

from verify_tcpcl_framing import append_crc32c, session_init
from verify_tcpcl_tls import OID, ROOT, create_ca, issue, openssl, read_scalars


FIXTURE = Path(__file__).with_name("tcpcl-tls-relay.test")
CLA = "InteropFixture.node.app[0].cla"
ENDPOINT = "InteropFixture.node.app[0].endpoint"
CONTACT = b"dtn!\x04\x01"
TERMINATE = b"\x05\x00\x00"
TERMINATE_REPLY = b"\x05\x01\x00"
SEGMENT_MRU = 32
TRANSFER_MRU = 4096


def exact(socket, length):
    data = bytearray()
    while len(data) < length:
        received = socket.recv(length - len(data))
        if not received:
            raise EOFError(f"TCPCL peer closed after {len(data)} of {length} bytes")
        data.extend(received)
    return bytes(data)


def verify_node(connection, node):
    certificate = x509.load_der_x509_certificate(connection.getpeercert(binary_form=True))
    names = certificate.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
    expected = b"\x16" + bytes([len(node)]) + node
    assert any(name.type_id.dotted_string == f"{OID}.8.11" and name.value == expected
               for name in names.get_values_for_type(x509.OtherName)), node


def expected_bundle():
    # dtnTime 1100, sequence 0, 40 s lifetime, ipn:10.0 -> ipn:11.1.
    primary = bytes.fromhex("890704028202820b018202820a008201008219044c00199c40")
    payload = bytes.fromhex("86010100025820") + bytes(range(1, 33))
    return b"\x9f" + append_crc32c(primary) + append_crc32c(payload) + b"\xff"


def receive_init(connection, expected_node):
    kind, keepalive, segment_mru, transfer_mru, length = struct.unpack("!BHQQH", exact(connection, 21))
    assert (kind, keepalive, segment_mru) == (7, 0, SEGMENT_MRU)
    assert transfer_mru >= len(expected_bundle())
    assert exact(connection, length) == expected_node
    assert exact(connection, 4) == bytes(4)


def receive_bundle(connection, repeated):
    # The BPA retains its copy across CLA restarts. Only the segment limit changes.
    expected = expected_bundle()
    limit = 16 if repeated else SEGMENT_MRU
    bundle = bytearray()
    while True:
        kind, flags, identifier = struct.unpack("!BBQ", exact(connection, 10))
        assert kind == 1 and identifier == 0
        if not bundle:
            assert flags == 2 and exact(connection, 4) == struct.pack("!I", 13)
            assert exact(connection, 13) == struct.pack("!BHHQ", 1, 1, 8, len(expected))
        else:
            assert flags in (0, 1)
        length, = struct.unpack("!Q", exact(connection, 8))
        assert length == min(limit, len(expected) - len(bundle)) and length > 0
        bundle.extend(exact(connection, length))
        assert len(bundle) <= len(expected)
        connection.sendall(struct.pack("!BBQQ", 2, flags, identifier, len(bundle)))
        if flags == 1:
            assert bundle == expected, (bundle.hex(), expected.hex())
            return


def send_bundle(connection):
    bundle = expected_bundle()
    for offset in range(0, len(bundle), SEGMENT_MRU):
        segment = bundle[offset:offset + SEGMENT_MRU]
        flags = (2 if offset == 0 else 0) | (1 if offset + len(segment) == len(bundle) else 0)
        header = struct.pack("!BBQ", 1, flags, 7)
        if flags & 2:
            header += struct.pack("!IBHHQ", 13, 1, 1, 8, len(bundle))
        connection.sendall(header + struct.pack("!Q", len(segment)) + segment)
        assert exact(connection, 18) == struct.pack("!BBQQ", 2, flags, 7, offset + len(segment))


def exchange(connection, inet_active, control):
    local_node = b"ipn:11.0" if inet_active else b"ipn:10.0"
    remote_node = b"ipn:10.0" if inet_active else b"ipn:11.0"
    assert connection.version() == "TLSv1.3"
    verify_node(connection, remote_node)
    if control == "chain":
        # Inspect the transmitted order, independently of local path building.
        leaf, intermediate = map(x509.load_der_x509_certificate, connection.get_unverified_chain())
        assert leaf.issuer == intermediate.subject
        assert intermediate.subject == x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, "intermediate")])
        assert intermediate.extensions.get_extension_for_class(x509.BasicConstraints).value.ca
    if inet_active:
        receive_init(connection, remote_node)
    if control in SESSION_FAILURES:
        advertised = b"" if control == "missing-session" else b"ipn:12.0"
        connection.sendall(session_init(0, SEGMENT_MRU, TRANSFER_MRU, advertised))
        assert exact(connection, 3) == b"\x05\x00\x04"
        connection.sendall(b"\x05\x01\x04")
        connection.unwrap().close()
        return
    repeated = control == "smaller-mru"
    init = session_init(0, 16 if repeated else SEGMENT_MRU, TRANSFER_MRU, local_node)
    connection.sendall(init)
    if inet_active:
        receive_bundle(connection, repeated)
        assert exact(connection, 3) == TERMINATE
        connection.sendall(TERMINATE_REPLY)
    else:
        receive_init(connection, remote_node)
        send_bundle(connection)
        connection.sendall(TERMINATE)
        assert exact(connection, 3) == TERMINATE_REPLY
    connection.unwrap().close()


SESSION_FAILURES = ("wrong-session", "missing-session")
ACCEPTED = ("matched", "normalized-ipn", "mixed", "chain", "no-usage", "other-dns")
REJECTED_IDENTITIES = ("wrong-certificate", "non-node-uri", "missing-name", "wrong-string",
                       "bad-uri", "service", "missing-intermediate", "expired", "wrong-purpose",
                       "wrong-usage", "both-incorrect", "invalid-signature")


def issue_controls(work):
    openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-subj", "/CN=intermediate", "-keyout", "intermediate.key",
            "-out", "intermediate.csr", work=work)
    (work / "intermediate.ext").write_text(
        "basicConstraints=critical,CA:TRUE,pathlen:0\nkeyUsage=critical,keyCertSign,cRLSign\n")
    openssl("x509", "-req", "-days", "1", "-in", "intermediate.csr", "-CA", "test-ca.pem",
            "-CAkey", "test-ca.key", "-CAcreateserial", "-extfile", "intermediate.ext",
            "-out", "intermediate.pem", work=work)
    for peer, node in (("source", "ipn:10.0"), ("sink", "ipn:11.0")):
        issue(peer + "-other-dns", node, work, extra_dns="other.invalid")
        issue(peer + "-missing-name", (), work)
        issue(peer + "-wrong-string", node, work, encoding="UTF8")
        issue(peer + "-bad-uri", "ipn:", work)
        issue(peer + "-service", node[:-1] + "1", work)
        issue(peer + "-expired", node, work, expired=True)
        issue(peer + "-wrong-purpose", node, work, bundle_security=False)
        issue(peer + "-wrong-usage", node, work, key_usage="keyAgreement")
        issue(peer + "-both-incorrect", node, work, key_usage="keyAgreement", bundle_security=False)
        issue(peer + "-no-usage", node, work, key_usage=None, bundle_security=None)
        issue(peer + "-invalid-signature", node, work)
        cert = peer + "-invalid-signature.pem"
        openssl("x509", "-in", cert, "-badsig", "-out", peer + "-invalid.pem", work=work)
        (work / (peer + "-invalid.pem")).replace(work / cert)
        issue(peer + "-chain", node, work, issuer="intermediate")
        # Present exactly the same leaf with and without its issuing certificate.
        leaf = work / (peer + "-chain.pem")
        (work / (peer + "-missing-intermediate.pem")).write_bytes(leaf.read_bytes())
        leaf.write_bytes(leaf.read_bytes() + (work / "intermediate.pem").read_bytes())


def run_wire_peer(connection, context, inet_active, control):
    connection.settimeout(5)
    peer_contact = b"dtn!\x04\x00" if control == "no-tls" else CONTACT
    if not inet_active:
        connection.sendall(peer_contact)
    assert exact(connection, len(CONTACT)) == CONTACT
    if inet_active:
        connection.sendall(peer_contact)
    if control == "no-tls":
        # RFC 9174 §4.3. Negotiation fails before either side sends SESS_INIT.
        assert exact(connection, 3) == b"\x05\x00\x04"
        connection.sendall(b"\x05\x01\x04")
        return
    try:
        with context.wrap_socket(connection, server_side=inet_active) as secured:
            if control in REJECTED_IDENTITIES:
                # The TLS 1.3 client may return from its handshake before the server alerts.
                data = secured.recv(1)
                raise AssertionError(f"Expected certificate alert, got {data!r}")
            else:
                exchange(secured, inet_active, control)
    except ssl.SSLError as error:
        if control not in REJECTED_IDENTITIES or error.reason != "SSLV3_ALERT_BAD_CERTIFICATE":
            raise
        print(f"{control} alert {error.reason}", flush=True)


def build_relay(work, mode):
    subprocess.run(["opp_test", "gen", "-w", str(work), str(FIXTURE)], check=True)
    subprocess.run(["opp_makemake", "-f", "--deep", "--make-so", "-o", "TcpclRelay",
                    f"-I{ROOT / 'src'}", f"-I{os.environ['INET_ROOT']}/src", "-DINET_IMPORT"],
                   cwd=work, check=True)
    subprocess.run([sys.executable, ROOT / "tests/ardora_jobs.py", "make", f"MODE={mode}"], cwd=work, check=True)
    return [str(ROOT / "bin" / "ardora"), f"--{mode}", "-l", str(work / "TcpclRelay")]


def wait_for_port(process, path, startup_timeout):
    deadline = time.monotonic() + startup_timeout
    while time.monotonic() < deadline and process.poll() is None:
        if path.exists() and (port := path.read_text().strip()):
            return int(port)
        time.sleep(0.01)
    raise RuntimeError("The simulation did not publish its loopback port")


def run_case(work, binary, fixture, inet_active, control, startup_timeout):
    reconnect = control in ("smaller-mru", "changed-credential")
    succeeded = control in ACCEPTED or control == "smaller-mru"
    role = "Active" if inet_active else "Passive"
    directory = work / f"{role.lower()}-{control}"
    directory.mkdir()
    peer = "sink" if inet_active else "source"
    certificate = peer
    if not reconnect and control not in ("matched", "no-tls", *SESSION_FAILURES):
        certificate = {"wrong-certificate": "wrong", "non-node-uri": "web",
                       "normalized-ipn": peer + "-explicit"}.get(control, f"{peer}-{control}")
    key = peer + "-chain" if control == "missing-intermediate" else certificate
    local_certificate = "source" if inet_active else "sink"
    if control == "chain":
        local_certificate += "-chain"
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER if inet_active else ssl.PROTOCOL_TLS_CLIENT)
    context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.check_hostname = False
    context.verify_mode = ssl.CERT_REQUIRED
    context.load_verify_locations(work / "test-ca.pem")
    context.load_cert_chain(work / f"{certificate}.pem", work / f"{key}.key")
    with socket.socket() as listener, (directory / "simulation.log").open("w") as log:
        arguments = [*binary, "-u", "Cmdenv", "-n", str(fixture),
                     "-f", str(fixture / "omnetpp.ini"), "-c", "Reconnect" if reconnect else role, "--cmdenv-express-mode=true",
                     "--output-scalar-file=result.sca",
                     f'--*.node.app[0].cla.tlsCaFile="{work / "test-ca.pem"}"',
                     f'--*.node.app[0].cla.tlsCertificateFile="{work / (local_certificate + ".pem")}"',
                     f'--*.node.app[0].cla.tlsKeyFile="{work / (local_certificate + ".key")}"']
        if inet_active:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(startup_timeout)
            arguments.append(f"--*.relay.app[0].port={listener.getsockname()[1]}")
        process = subprocess.Popen(arguments, cwd=directory, stdout=log, stderr=subprocess.STDOUT)
        try:
            if reconnect:
                first, _ = listener.accept()
                with first:
                    run_wire_peer(first, context, True, "matched")
                if control == "changed-credential":
                    context.load_cert_chain(work / "wrong.pem", work / "wrong.key")
                control = "smaller-mru" if succeeded else "wrong-certificate"
                listener.settimeout(8)
            if inet_active:
                connection, _ = listener.accept()
            else:
                port = wait_for_port(process, directory / "relay.port", startup_timeout)
                connection = socket.create_connection(("127.0.0.1", port), timeout=5)
            with connection:
                # Keep the TCP endpoint open after the TLS wrapper closes.
                # EOF alone could also come from relay destruction at shutdown.
                with connection.dup() as transport:
                    run_wire_peer(connection, context, inet_active, control)
                    if not succeeded:
                        transport.settimeout(5)
                        if transport.recv(1):
                            raise RuntimeError("Unexpected bytes after negative negotiation")
            assert process.wait(timeout=8) == 0
        except Exception as error:
            raise RuntimeError(f"{directory.name} failed\n{(directory / 'simulation.log').read_text()}") from error
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
    scalars = read_scalars(directory / "result.sca")
    if not succeeded and scalars.get(("InteropFixture.relay.app[0]", "peerClosed")) != 1 + reconnect:
        raise RuntimeError(f"{directory.name} missing simulated TCP peer closure")
    assert scalars[CLA, "failed"] == (not succeeded), directory.name
    assert scalars[CLA, "started"] == scalars[CLA, "terminated"] == reconnect + succeeded, directory.name
    assert scalars[CLA, "tlsHandshakes"] == reconnect + (succeeded or control in SESSION_FAILURES), directory.name
    assert scalars[CLA, "acknowledged"] == reconnect + (inet_active and succeeded), directory.name
    assert scalars[CLA, "received"] == scalars[ENDPOINT, "delivered"] == (not inet_active and succeeded), directory.name
    print(f"{directory.name}: passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--work-dir", type=Path, help="retain run artifacts in a new directory")
    parser.add_argument("--startup-timeout", type=int, default=8, metavar="SECONDS",
                        help="wall time for the simulator to open its loopback connection or publish its port")
    args = parser.parse_args()
    if args.startup_timeout <= 0:
        parser.error("--startup-timeout must be positive")

    def run(work):
        binary = build_relay(work, args.mode)
        fixture = work / FIXTURE.stem.replace("-", "_")
        create_ca("test-ca", work)
        issue("source", "ipn:10.0", work)
        issue("sink", "ipn:11.0", work)
        issue("wrong", "ipn:12.0", work)
        issue("web", "https://example.org/", work)
        # RFC 9758 identifies the same default allocator in both forms.
        issue("source-explicit", "IPN:0.10.0", work)
        issue("sink-explicit", "IPN:0.11.0", work)
        # A non-node URI must not mask a subsequent matching BundleEID.
        issue("source-mixed", ("https://example.org/", "ipn:10.0"), work)
        issue("sink-mixed", ("https://example.org/", "ipn:11.0"), work)
        issue_controls(work)
        for inet_active in (True, False):
            for control in (*ACCEPTED, *SESSION_FAILURES, "no-tls", *REJECTED_IDENTITIES):
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)

        for control in ("smaller-mru", "changed-credential"):
            run_case(work, binary, fixture, True, control, args.startup_timeout)

    if args.work_dir:
        work = args.work_dir.resolve()
        work.mkdir(parents=True)
        try:
            run(work)
        finally:
            for key in work.glob("*.key"):
                key.unlink()
    else:
        with tempfile.TemporaryDirectory(prefix="inet-tcpcl-peer-") as directory:
            run(Path(directory))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run TLS checks with Python assertions enabled")
    main()
