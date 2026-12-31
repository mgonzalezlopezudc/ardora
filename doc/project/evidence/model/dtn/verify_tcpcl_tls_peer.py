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
from base64 import b64encode
from datetime import UTC, datetime, timedelta
from pathlib import Path
from textwrap import wrap

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec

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
# These are observed adapter outcomes. Explicit OpenSSL checks below distinguish
# acceptance under default settings from enforcement of a policy or CRL.
CRL_CASES = {
    "crl-clear": None,
    "crl-leaf-revoked": "error 23 at 0 depth lookup: certificate revoked",
    "crl-issuer-revoked": "error 23 at 1 depth lookup: certificate revoked",
    "crl-missing": "unable to get certificate CRL",
}
STATUS_CASES = {
    "crl-expired": "error 12 at 0 depth lookup: CRL has expired",
    "crl-not-yet-valid": "error 11 at 0 depth lookup: CRL is not yet valid",
    "crl-signer-usage": "error 35 at 0 depth lookup: key usage does not include CRL signing",
}
CRL_CHECKS = CRL_CASES | STATUS_CASES
POLICY_CASES = {
    "directory-allowed": None,
    "directory-excluded": "excluded subtree violation",
    "policy-present": None,
    "policy-missing": "no explicit policy",
    **CRL_CASES,
    "rsa-sha256": None,
}
SUBJECT_CASES = ("empty-subject", "subject-without-cn")
LEGACY_CERTIFICATES = {"cert-v1": 1, "cert-v2": 2}
TLS_SUITES = {"aes128": "TLS_AES_128_GCM_SHA256", "chacha20": "TLS_CHACHA20_POLY1305_SHA256"}
ROLE_PURPOSES = {"role-purpose": None, "opposite-purpose": "unsuitable certificate purpose"}
TLS_GROUPS = {"cert-v3": None, "group-p256": ("prime256v1", 0x0017), "group-x25519": ("X25519", 0x001d)}
DEFAULT_TLS_CASES = ("tls-default-first", "tls-default-second")

PATH_CHECKS = PATH_CASES | ROLE_PURPOSES | POLICY_CASES | STATUS_CASES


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


def reissue(work, name, issuer, *, extension=None, critical=True, validity=None, subject=None,
            include_extensions=True):
    # Keep the same public key and unrelated certificate fields for paired controls.
    original = x509.load_pem_x509_certificate((work / f"{name}.pem").read_bytes())
    valid_from, valid_until = validity or (original.not_valid_before_utc, original.not_valid_after_utc)
    builder = (x509.CertificateBuilder()
               .subject_name(original.subject if subject is None else subject)
               .issuer_name(original.issuer).public_key(original.public_key())
               .serial_number(x509.random_serial_number()).not_valid_before(valid_from).not_valid_after(valid_until))
    if include_extensions:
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
    now = datetime.now(UTC)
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


def issue_crl(work, issuer, revoked, *, validity=None):
    authority = x509.load_pem_x509_certificate((work / f"{issuer}.pem").read_bytes())
    signer = serialization.load_pem_private_key((work / f"{issuer}.key").read_bytes(), password=None)
    now = datetime.now(UTC)
    last_update, next_update = validity or (now, now + timedelta(hours=12))
    builder = (x509.CertificateRevocationListBuilder().issuer_name(authority.subject)
               .last_update(last_update).next_update(next_update)
               .add_extension(x509.AuthorityKeyIdentifier.from_issuer_public_key(authority.public_key()), False)
               .add_extension(x509.CRLNumber(1 if revoked is None else 2), False))
    if revoked is not None:
        entry = (x509.RevokedCertificateBuilder().serial_number(revoked.serial_number)
                 .revocation_date(now).build())
        builder = builder.add_revoked_certificate(entry)
    return builder.sign(signer, hashes.SHA256()).public_bytes(serialization.Encoding.PEM)


def issue_rsa(work, name, issuer, extensions):
    openssl("req", "-quiet", "-new", "-newkey", "rsa:2048", "-noenc", "-subj", f"/CN={name}",
            "-keyout", f"{name}.key", "-out", f"{name}.csr", work=work)
    openssl("x509", "-req", "-sha256", "-days", "1", "-in", f"{name}.csr", "-CA", f"{issuer}.pem",
            "-CAkey", f"{issuer}.key", "-CAcreateserial", "-extfile", f"{extensions}.ext",
            "-out", f"{name}.pem", work=work)


def issue_policy_controls(work):
    issuer = "intermediate"
    root = "test-ca"
    directory = x509.Name([x509.NameAttribute(x509.NameOID.ORGANIZATION_NAME, "TCPCL peer")])
    subtree = x509.DirectoryName(directory)
    allowed = reissue(work, issuer, root, extension=x509.NameConstraints([subtree], None))
    excluded = reissue(work, issuer, root, extension=x509.NameConstraints([subtree], [subtree]))
    policy = x509.CertificatePolicies([x509.PolicyInformation(x509.ObjectIdentifier("1.3.6.1.4.1.32473.2"), None)])
    (work / "policy-ca.pem").write_bytes(reissue(work, issuer, root, extension=policy, critical=False))
    constrained = reissue(work, "policy-ca", root, extension=x509.PolicyConstraints(0, None))
    anchor = (work / "test-ca.pem").read_bytes()
    authority = x509.load_pem_x509_certificate((work / "intermediate.pem").read_bytes())
    issue_rsa(work, "rsa-ca", root, issuer)
    for peer in ("source", "sink"):
        base = f"{peer}-missing-intermediate"
        leaf = x509.load_pem_x509_certificate((work / f"{base}.pem").read_bytes())
        subject = x509.Name([*directory, *leaf.subject])
        named = reissue(work, base, issuer, subject=subject)
        variants = {
            "directory-allowed": named + allowed,
            "directory-excluded": named + excluded,
            "policy-present": reissue(work, base, issuer, extension=policy, critical=False) + constrained,
            "policy-missing": (work / f"{base}.pem").read_bytes() + constrained,
        }
        for control, chain in variants.items():
            path = work / f"{peer}-{control}.pem"
            path.write_bytes(chain)
            path.with_suffix(".key").hardlink_to(work / f"{peer}-chain.key")

        # Keep the peer chain identical. Only the status in the trust file changes.
        for control in CRL_CASES:
            if control == "crl-missing":
                continue
            ca_crl = issue_crl(work, root, authority if control == "crl-issuer-revoked" else None)
            leaf_crl = issue_crl(work, issuer, leaf if control == "crl-leaf-revoked" else None)
            (work / f"{peer}-{control}-trust.pem").write_bytes(anchor + ca_crl + leaf_crl)

        issue_rsa(work, f"{peer}-rsa-sha256", "rsa-ca", peer)
        path = work / f"{peer}-rsa-sha256.pem"
        rsa_leaf = x509.load_pem_x509_certificate(path.read_bytes())
        assert rsa_leaf.signature_algorithm_oid == x509.oid.SignatureAlgorithmOID.RSA_WITH_SHA256
        path.write_bytes(path.read_bytes() + (work / "rsa-ca.pem").read_bytes())


def issue_status_controls(work):
    issuer = "intermediate"
    root = "test-ca"
    anchor = (work / f"{root}.pem").read_bytes()
    ca_crl = issue_crl(work, root, None)
    leaf_crl = issue_crl(work, issuer, None)
    now = datetime.now(UTC)
    hour = timedelta(hours=1)
    lists = {
        "crl-expired": issue_crl(work, issuer, None, validity=(now - 2 * hour, now - hour)),
        "crl-not-yet-valid": issue_crl(work, issuer, None, validity=(now + hour, now + 2 * hour)),
        "crl-signer-usage": leaf_crl,
    }
    # Keep certificate signing authorized and remove only CRL signing from
    # the intermediate. The leaf, issuer key and current CRL remain valid.
    no_crl_sign = x509.KeyUsage(digital_signature=False, content_commitment=False, key_encipherment=False,
                               data_encipherment=False, key_agreement=False, key_cert_sign=True,
                               crl_sign=False, encipher_only=False, decipher_only=False)
    restricted = reissue(work, issuer, root, extension=no_crl_sign)
    for peer in ("source", "sink"):
        for control, crl in lists.items():
            (work / f"{peer}-{control}-trust.pem").write_bytes(anchor + ca_crl + crl)
        leaf = (work / f"{peer}-missing-intermediate.pem").read_bytes()
        (work / f"{peer}-crl-signer-usage.pem").write_bytes(leaf + restricted)


def verify_path_control(work, certificate, inet_active, expected_error, *, trust="test-ca.pem", flags=()):
    chain_path = work / f"{certificate}.pem"
    # Let OpenSSL read single leaves directly. The Python X.509 parser
    # supports v1 and v3 only, while this profile also checks v2 rejection.
    leaf_path = chain_path
    options = []
    if chain_path.read_bytes().count(b"-----BEGIN CERTIFICATE-----") > 1:
        leaf, *issuers = x509.load_pem_x509_certificates(chain_path.read_bytes())
        leaf_path = work / f"{certificate}-leaf.pem"
        leaf_path.write_bytes(leaf.public_bytes(serialization.Encoding.PEM))
        issuers_path = work / f"{certificate}-issuers.pem"
        issuers_path.write_bytes(b"".join(issuer.public_bytes(serialization.Encoding.PEM) for issuer in issuers))
        options = ["-untrusted", str(issuers_path)]
    purpose = "sslserver" if inet_active else "sslclient"
    checked = subprocess.run(["openssl", "verify", "-CAfile", trust, "-no-CApath", "-no-CAstore",
                              "-purpose", purpose, *flags, *options, str(leaf_path)],
                             cwd=work, capture_output=True, text=True, env=dict(os.environ, LC_ALL="C"))
    if expected_error is None:
        assert checked.returncode == 0, (certificate, checked.stderr)
    else:
        assert checked.returncode != 0 and expected_error in checked.stderr, (certificate, checked.stderr)
        print(f"{certificate} path preflight: {expected_error}", flush=True)


def run_wire_peer(connection, context, inet_active, control, server_hello=None):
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
    reject_certificate = (control in (*REJECTED_IDENTITIES, *LEGACY_CERTIFICATES)
                          or PATH_CHECKS.get(control) is not None)
    try:
        with context.wrap_socket(connection, server_side=inet_active) as secured:
            if control == "tls12-only":
                raise AssertionError("Session accepted without TLS 1.3")
            if reject_certificate:
                # The TLS 1.3 client may return from its handshake before the server alerts.
                data = secured.recv(1)
                raise AssertionError(f"Expected certificate alert, got {data!r}")
            else:
                tls_parameters = None
                if server_hello is not None:
                    tls_parameters = verify_tls_parameters(secured, server_hello, TLS_GROUPS.get(control))
                if control in TLS_SUITES:
                    assert secured.cipher()[0] == TLS_SUITES[control], secured.cipher()
                exchange(secured, inet_active, control)
                return tls_parameters
    except ssl.SSLError as error:
        if control == "tls12-only":
            # The server detects the version mismatch. The client receives its alert.
            expected = "UNSUPPORTED_PROTOCOL" if inet_active else "TLSV1_ALERT_PROTOCOL_VERSION"
            assert error.reason == expected, error.reason
        elif not reject_certificate or error.reason != "SSLV3_ALERT_BAD_CERTIFICATE":
            raise
        print(f"{control} alert {error.reason}", flush=True)


def der_value(tag, payload):
    size = len(payload)
    if size < 128:
        length = bytes([size])
    else:
        size_bytes = size.to_bytes((size.bit_length() + 7) // 8, "big")
        length = bytes([0x80 | len(size_bytes)]) + size_bytes
    return bytes([tag]) + length + payload


def issue_legacy_leaf(work, base, certificate, version):
    # The builder emits v3. Replace its version in the TBS (to-be-signed)
    # SEQUENCE and sign the resulting leaf with the fixture CA.
    tbs = base.tbs_certificate_bytes
    assert tbs[0] == 0x30
    length_octets = (tbs[1] & 0x7f) if tbs[1] & 0x80 else 0
    fields = tbs[2 + length_octets:]
    assert fields.startswith(b"\xa0\x03\x02\x01\x02")
    fields = fields[5:]
    if version == 2:
        fields = der_value(0xa0, der_value(0x02, b"\x01")) + fields
    tbs = der_value(0x30, fields)
    ca = serialization.load_pem_private_key((work / "test-ca.key").read_bytes(), password=None)
    signature = ca.sign(tbs, ec.ECDSA(hashes.SHA256()))
    algorithm = bytes.fromhex("300a06082a8648ce3d040302")  # ecdsa-with-SHA256 AlgorithmIdentifier
    encoded = b64encode(der_value(0x30, tbs + algorithm + der_value(0x03, b"\x00" + signature))).decode("ascii")
    certificate.write_text("\n".join(["-----BEGIN CERTIFICATE-----", *wrap(encoded, 64),
                                      "-----END CERTIFICATE-----", ""]), encoding="ascii")


def issue_profile_controls(work):
    bundle_purpose = x509.ObjectIdentifier(f"{OID}.3.35")
    client = x509.oid.ExtendedKeyUsageOID.CLIENT_AUTH
    server = x509.oid.ExtendedKeyUsageOID.SERVER_AUTH
    for peer, role, opposite in (("source", client, server), ("sink", server, client)):
        plain = x509.load_pem_x509_certificate(reissue(work, peer, "test-ca", include_extensions=False))
        v3 = x509.load_pem_x509_certificate((work / f"{peer}.pem").read_bytes())
        assert not plain.extensions and v3.version == x509.Version.v3
        for control, version in LEGACY_CERTIFICATES.items():
            path = work / f"{peer}-{control}.pem"
            issue_legacy_leaf(work, plain, path, version)
            path.with_suffix(".key").hardlink_to(work / f"{peer}.key")
        for control, purpose in (("role-purpose", role), ("opposite-purpose", opposite)):
            path = work / f"{peer}-{control}.pem"
            path.write_bytes(reissue(work, peer, "test-ca",
                                     extension=x509.ExtendedKeyUsage([bundle_purpose, purpose]), critical=False))
            path.with_suffix(".key").hardlink_to(work / f"{peer}.key")


def verify_legacy_leaf(work, certificate, version):
    fields = subprocess.check_output(["openssl", "x509", "-in", f"{certificate}.pem", "-noout", "-text"],
                                     cwd=work, text=True, env=dict(os.environ, LC_ALL="C"))
    assert f"Version: {version} (0x{version - 1})" in fields, certificate
    assert "X509v3 extensions:" not in fields, certificate


def record_tls_parameters(context, group, client_hello):
    if group:
        context.set_ecdh_curve(group)
    server_hello = []

    def observe(_socket, _direction, _version, content_type, message_type, data):
        if content_type == 22:  # handshake
            if message_type == 2:  # server_hello
                server_hello.append(data)
            elif message_type == 1:  # client_hello
                client_hello.append(data)

    # CPython exposes the handshake callback on SSLContext. The TLS 1.3
    # ServerHello key_share extension identifies the negotiated group.
    context._msg_callback = observe
    return server_hello


def hello_key_share(message, offset):
    extensions_size, = struct.unpack_from("!H", message, offset)
    offset += 2
    assert offset + extensions_size == len(message)
    share = None
    while offset < len(message):
        kind, size = struct.unpack_from("!HH", message, offset)
        offset += 4
        assert offset + size <= len(message)
        if kind == 51:
            assert share is None
            share = message[offset:offset + size]
        offset += size
    assert share is not None, "TLS hello lacks a key_share extension"
    return share


def verify_tls_parameters(connection, server_hello, expected_group):
    # Use the final ServerHello, after a possible HelloRetryRequest.
    hello = server_hello[-1]
    offset = 39 + hello[38]  # session ID precedes the suite and compression
    assert hello[offset + 2] == 0
    key_share = hello_key_share(hello, offset + 3)
    group, key_size = struct.unpack_from("!HH", key_share)
    server_key = key_share[4:]
    assert len(server_key) == key_size and key_size > 0

    cipher, version, _ = connection.cipher()
    # RFC 9325 §4.3 refers to RFC 8446 §9.1 for TLS 1.3 cipher suites.
    assert version == "TLSv1.3"
    assert cipher in ("TLS_AES_128_GCM_SHA256", "TLS_AES_256_GCM_SHA384", "TLS_CHACHA20_POLY1305_SHA256")
    if expected_group:
        assert group == expected_group[1], (expected_group, group)
    print(f"TLS {version[3:]} cipher suite {cipher}, key share group 0x{group:04x}", flush=True)
    return group, server_key


def selected_client_share(client_hello, group):
    # Use the last ClientHello if the peer requested a different group.
    offset = 39 + client_hello[38]
    suites_size, = struct.unpack_from("!H", client_hello, offset)
    offset += 2 + suites_size
    offset += 1 + client_hello[offset]  # legacy compression methods
    shares = hello_key_share(client_hello, offset)
    shares_size, = struct.unpack_from("!H", shares)
    assert 2 + shares_size == len(shares)
    offset = 2
    while offset < len(shares):
        offered_group, key_size = struct.unpack_from("!HH", shares, offset)
        offset += 4
        assert key_size > 0 and offset + key_size <= len(shares)
        if offered_group == group:
            return shares[offset:offset + key_size]
        offset += key_size
    raise AssertionError(f"ClientHello did not offer selected key share group 0x{group:04x}")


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
    succeeded = (control in (*ACCEPTED, *SUBJECT_CASES, *TLS_GROUPS, *TLS_SUITES, *DEFAULT_TLS_CASES,
                             "paced", "smaller-mru")
                 or (control in PATH_CHECKS and PATH_CHECKS[control] is None))
    role = "Active" if inet_active else "Passive"
    directory = work / f"{role.lower()}-{control}"
    directory.mkdir()
    peer = "sink" if inet_active else "source"
    certificate = peer
    if not reconnect and control not in ("matched", "no-tls", "paced", "tls12-only", *SESSION_FAILURES,
                                        *TLS_GROUPS, *TLS_SUITES, *DEFAULT_TLS_CASES):
        certificate = {"wrong-certificate": "wrong", "non-node-uri": "web",
                       "normalized-ipn": peer + "-explicit"}.get(control, f"{peer}-{control}")
    key = peer + "-chain" if control == "missing-intermediate" else certificate
    local_certificate = "source" if inet_active else "sink"
    trust = "test-ca.pem"
    if control in CRL_CHECKS:
        certificate = key = peer + "-chain"
        if control == "crl-signer-usage":
            certificate = f"{peer}-{control}"
        if control != "crl-missing":
            trust = f"{peer}-{control}-trust.pem"
    if control in ("chain", "rsa-sha256"):
        local_certificate += f"-{control}"
    if control in LEGACY_CERTIFICATES:
        verify_legacy_leaf(work, certificate, LEGACY_CERTIFICATES[control])
    if control in CRL_CHECKS or control in ("policy-present", "policy-missing"):
        verify_path_control(work, certificate, inet_active, None, trust=trust)
        flags = ("-crl_check_all",) if control in CRL_CHECKS else ("-policy_check", "-policy", "anyPolicy")
        verify_path_control(work, certificate, inet_active, PATH_CHECKS[control], trust=trust, flags=flags)
    elif control in (*PATH_CHECKS, *SUBJECT_CASES, *LEGACY_CERTIFICATES, "cert-v3"):
        verify_path_control(work, certificate, inet_active, PATH_CHECKS.get(control), trust=trust)
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER if inet_active else ssl.PROTOCOL_TLS_CLIENT)
    if control == "tls12-only":
        context.minimum_version = context.maximum_version = ssl.TLSVersion.TLSv1_2
    else:
        context.minimum_version = ssl.TLSVersion.TLSv1_3
    context.check_hostname = False
    context.verify_mode = ssl.CERT_REQUIRED
    context.load_verify_locations(work / "test-ca.pem")
    context.load_cert_chain(work / f"{certificate}.pem", work / f"{key}.key")
    group = TLS_GROUPS.get(control)
    measure = control in (*TLS_GROUPS, *TLS_SUITES, *DEFAULT_TLS_CASES)
    client_hello = []
    server_hello = record_tls_parameters(context, group[0] if group else None, client_hello) if measure else None
    signatures = []
    if control == "rsa-sha256":
        def record_signature(_socket, direction, _version, content_type, message_type, data):
            if content_type == 22 and message_type == 15:  # CertificateVerify
                signatures.append((direction, struct.unpack_from("!H", data, 4)[0]))
        context._msg_callback = record_signature
    with socket.socket() as listener, (directory / "simulation.log").open("w") as log:
        arguments = [*binary, "-u", "Cmdenv", "-n", str(fixture),
                     "-f", str(fixture / "omnetpp.ini"), "-c", "Reconnect" if reconnect else role, "--cmdenv-express-mode=true",
                     "--output-scalar-file=result.sca",
                     f'--*.node.app[0].cla.tlsCaFile="{work / trust}"',
                     f'--*.node.app[0].cla.tlsCertificateFile="{work / (local_certificate + ".pem")}"',
                     f'--*.node.app[0].cla.tlsKeyFile="{work / (local_certificate + ".key")}"']
        if inet_active:
            listener.bind(("127.0.0.1", 0))
            listener.listen(1)
            listener.settimeout(startup_timeout)
            arguments.append(f"--*.relay.app[0].port={listener.getsockname()[1]}")
        environment = os.environ.copy()
        if control in CRL_CHECKS:
            arguments.append("--*.node.app[0].cla.tlsCheckCrl=true")
        if control == "paced":
            arguments.extend(["--*.node.app[0].cla.segmentWriteSize=11B",
                              "--*.node.app[0].cla.segmentWriteInterval=1ms"])
        if control in TLS_SUITES:
            # Limit only this simulation process. The independent peer checks
            # which suite was actually negotiated before exchanging bundles.
            config = directory / "openssl.cnf"
            config.write_text("openssl_conf = init\n[init]\nssl_conf = settings\n[settings]\n"
                              "system_default = profile\n[profile]\nCiphersuites = " + TLS_SUITES[control] + "\n")
            environment["OPENSSL_CONF"] = str(config.resolve())
        process = subprocess.Popen(arguments, cwd=directory, env=environment, stdout=log, stderr=subprocess.STDOUT)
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
                    tls_parameters = run_wire_peer(connection, context, inet_active, control, server_hello)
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
    if control == "rsa-sha256":
        assert sorted(signatures) == [("read", 0x0804), ("write", 0x0804)], signatures
        print("TLS CertificateVerify both directions: rsa_pss_rsae_sha256 (0x0804)", flush=True)
    scalars = read_scalars(directory / "result.sca")
    if not succeeded and scalars.get(("InteropFixture.relay.app[0]", "peerClosed")) != 1 + reconnect:
        raise RuntimeError(f"{directory.name} missing simulated TCP peer closure")
    assert scalars[CLA, "failed"] == (not succeeded), directory.name
    assert scalars[CLA, "started"] == scalars[CLA, "terminated"] == reconnect + succeeded, directory.name
    assert scalars[CLA, "tlsHandshakes"] == reconnect + (succeeded or control in SESSION_FAILURES), directory.name
    assert scalars[CLA, "acknowledged"] == reconnect + (inet_active and succeeded), directory.name
    assert scalars[CLA, "received"] == scalars[ENDPOINT, "delivered"] == (not inet_active and succeeded), directory.name
    if control in DEFAULT_TLS_CASES and inet_active:
        group, _ = tls_parameters
        tls_parameters = group, selected_client_share(client_hello[-1], group)
    print(f"{directory.name}: passed", flush=True)
    return tls_parameters


def run_status_and_default_tls(work, binary, fixture, startup_timeout):
    issue_status_controls(work)
    for inet_active in (True, False):
        for control in STATUS_CASES:
            run_case(work, binary, fixture, inet_active, control, startup_timeout)
        (first_group, first_key), (second_group, second_key) = (
            run_case(work, binary, fixture, inet_active, control, startup_timeout)
            for control in DEFAULT_TLS_CASES
        )
        assert first_group == second_group and first_key != second_key
        role = "active ClientHello" if inet_active else "passive ServerHello"
        print(f"ARDORA {role}: distinct key shares in group 0x{first_group:04x}", flush=True)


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

        issue_profile_controls(work)
        for inet_active in (True, False):
            for control in ("cert-v3", *LEGACY_CERTIFICATES, *ROLE_PURPOSES, "group-p256", "group-x25519"):
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)

        run_case(work, binary, fixture, True, "paced", args.startup_timeout)
        for inet_active in (True, False):
            for control in (*TLS_SUITES, "tls12-only"):
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)

        issue_policy_controls(work)
        for inet_active in (True, False):
            for control in POLICY_CASES:
                run_case(work, binary, fixture, inet_active, control, args.startup_timeout)

        run_status_and_default_tls(work, binary, fixture, args.startup_timeout)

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
