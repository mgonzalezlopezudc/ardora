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
from datetime import datetime, timedelta, timezone
from pathlib import Path

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization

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
PATH_CASES = {
    "path-authorized": None,
    "path-non-ca": "invalid CA certificate",
    "path-no-cert-sign": "key usage does not include certificate signing",
    "path-length-allowed": None,
    "path-length-exceeded": "path length constraint exceeded",
    "dns-name-allowed": None,
    "dns-name-excluded": "excluded subtree violation",
    "noncritical-extension": None,
    "critical-extension": "unhandled critical extension",
    "not-yet-valid": "certificate is not yet valid",
}
SUBJECT_CASES = ("empty-subject", "subject-without-cn")


def issue_intermediate(name, issuer, work):
    openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-subj", f"/CN={name}", "-keyout", f"{name}.key",
            "-out", f"{name}.csr", work=work)
    (work / f"{name}.ext").write_text(
        "basicConstraints=critical,CA:TRUE,pathlen:0\nkeyUsage=critical,keyCertSign,cRLSign\n")
    openssl("x509", "-req", "-days", "1", "-in", f"{name}.csr", "-CA", f"{issuer}.pem",
            "-CAkey", f"{issuer}.key", "-CAcreateserial", "-extfile", f"{name}.ext",
            "-out", f"{name}.pem", work=work)


def issue_controls(work):
    issue_intermediate("intermediate", "test-ca", work)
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


def reissue(work, name, issuer, *, extension=None, critical=True, validity=None, subject=None):
    # Keep the same public key and unrelated certificate fields for paired controls.
    original = x509.load_pem_x509_certificate((work / f"{name}.pem").read_bytes())
    valid_from, valid_until = validity or (original.not_valid_before_utc, original.not_valid_after_utc)
    builder = (x509.CertificateBuilder()
               .subject_name(original.subject if subject is None else subject)
               .issuer_name(original.issuer).public_key(original.public_key())
               .serial_number(x509.random_serial_number()).not_valid_before(valid_from).not_valid_after(valid_until))
    for existing in original.extensions:
        if extension is None or existing.oid != extension.oid:
            builder = builder.add_extension(existing.value, critical=existing.critical)
    if extension is not None:
        builder = builder.add_extension(extension, critical=critical)
    signer = serialization.load_pem_private_key((work / f"{issuer}.key").read_bytes(), password=None)
    return builder.sign(signer, hashes.SHA256()).public_bytes(serialization.Encoding.PEM)


def issue_certificate_controls(work):
    issuer = "intermediate"
    root = "test-ca"
    authority = (work / f"{issuer}.pem").read_bytes()
    sign_usage = x509.KeyUsage(digital_signature=False, content_commitment=False, key_encipherment=False,
                              data_encipherment=False, key_agreement=False, key_cert_sign=False,
                              crl_sign=True, encipher_only=False, decipher_only=False)
    depth_one = reissue(work, issuer, root, extension=x509.BasicConstraints(ca=True, path_length=1))
    no_depth = reissue(work, issuer, root, extension=x509.BasicConstraints(ca=True, path_length=None))
    (work / "profile-ca.pem").write_bytes(no_depth)
    # Both authority variants retain the same subject and signing key as the valid intermediate.
    non_ca = reissue(work, issuer, root, extension=x509.BasicConstraints(ca=False, path_length=None))
    no_cert_sign = reissue(work, "profile-ca", root, extension=sign_usage)
    issue_intermediate("subordinate", issuer, work)
    subordinate = (work / "subordinate.pem").read_bytes()
    dns = x509.DNSName("peer.example")
    permitted = reissue(work, issuer, root, extension=x509.NameConstraints([dns], None))
    excluded = reissue(work, issuer, root, extension=x509.NameConstraints([dns], [dns]))
    opaque = x509.UnrecognizedExtension(x509.ObjectIdentifier("1.3.6.1.4.1.32473.1"), b"\x05\x00")
    now = datetime.now(timezone.utc)
    future = (now + timedelta(hours=4), now + timedelta(hours=8))
    organization = x509.Name([x509.NameAttribute(x509.NameOID.ORGANIZATION_NAME, "TCPCL peer")])

    for peer, node in (("source", "ipn:10.0"), ("sink", "ipn:11.0")):
        issue(f"{peer}-depth", node, work, issuer="subordinate")
        issue(f"{peer}-dns", node, work, issuer=issuer, extra_dns=dns.value)
        depth_leaf = (work / f"{peer}-depth.pem").read_bytes()
        dns_leaf = (work / f"{peer}-dns.pem").read_bytes()
        chain_leaf = (work / f"{peer}-missing-intermediate.pem").read_bytes()
        leaf = x509.load_pem_x509_certificate((work / f"{peer}.pem").read_bytes())
        san = leaf.extensions.get_extension_for_class(x509.SubjectAlternativeName).value
        variants = {
            "path-authorized": (chain_leaf + no_depth, f"{peer}-chain"),
            "path-non-ca": (chain_leaf + non_ca, f"{peer}-chain"),
            "path-no-cert-sign": (chain_leaf + no_cert_sign, f"{peer}-chain"),
            "path-length-allowed": (depth_leaf + subordinate + depth_one, f"{peer}-depth"),
            "path-length-exceeded": (depth_leaf + subordinate + authority, f"{peer}-depth"),
            "dns-name-allowed": (dns_leaf + permitted, f"{peer}-dns"),
            "dns-name-excluded": (dns_leaf + excluded, f"{peer}-dns"),
            "noncritical-extension": (reissue(work, peer, root, extension=opaque, critical=False), peer),
            "critical-extension": (reissue(work, peer, root, extension=opaque), peer),
            "not-yet-valid": (reissue(work, peer, root, validity=future), peer),
            # RFC 5280 requires a critical SAN when the Subject field is empty.
            "empty-subject": (reissue(work, peer, root, subject=x509.Name([]), extension=san), peer),
            "subject-without-cn": (reissue(work, peer, root, subject=organization), peer),
        }
        for control, (chain, key) in variants.items():
            path = work / f"{peer}-{control}.pem"
            path.write_bytes(chain)
            path.with_suffix(".key").hardlink_to(work / f"{key}.key")


def verify_path_control(work, certificate, inet_active, expected_error):
    chain_path = work / f"{certificate}.pem"
    leaf, *issuers = x509.load_pem_x509_certificates(chain_path.read_bytes())
    leaf_path = work / f"{certificate}-leaf.pem"
    leaf_path.write_bytes(leaf.public_bytes(serialization.Encoding.PEM))
    options = []
    if issuers:
        issuers_path = work / f"{certificate}-issuers.pem"
        issuers_path.write_bytes(b"".join(issuer.public_bytes(serialization.Encoding.PEM) for issuer in issuers))
        options = ["-untrusted", str(issuers_path)]
    purpose = "sslserver" if inet_active else "sslclient"
    checked = subprocess.run(["openssl", "verify", "-CAfile", "test-ca.pem", "-no-CApath", "-no-CAstore",
                              "-purpose", purpose, *options, str(leaf_path)],
                             cwd=work, capture_output=True, text=True, env=dict(os.environ, LC_ALL="C"))
    if expected_error is None:
        assert checked.returncode == 0, (certificate, checked.stderr)
    else:
        assert checked.returncode != 0 and expected_error in checked.stderr, (certificate, checked.stderr)
        print(f"{certificate} path preflight: {expected_error}", flush=True)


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
    reject_certificate = control in REJECTED_IDENTITIES or PATH_CASES.get(control) is not None
    try:
        with context.wrap_socket(connection, server_side=inet_active) as secured:
            if reject_certificate:
                # The TLS 1.3 client may return from its handshake before the server alerts.
                data = secured.recv(1)
                raise AssertionError(f"Expected certificate alert, got {data!r}")
            else:
                exchange(secured, inet_active, control)
    except ssl.SSLError as error:
        if not reject_certificate or error.reason != "SSLV3_ALERT_BAD_CERTIFICATE":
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
    succeeded = (control in (*ACCEPTED, *SUBJECT_CASES) or control == "smaller-mru"
                 or (control in PATH_CASES and PATH_CASES[control] is None))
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
    if control in PATH_CASES or control in SUBJECT_CASES:
        verify_path_control(work, certificate, inet_active, PATH_CASES.get(control))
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

        issue_certificate_controls(work)
        for inet_active in (True, False):
            for control in PATH_CASES:
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)
        for inet_active in (True, False):
            for control in SUBJECT_CASES:
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)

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
