# SPDX-License-Identifier: LGPL-3.0-or-later

"""Run native TCPCLv4 TLS controls with temporary PKIX credentials."""

import argparse
import os
import shlex
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[5]
FIXTURE = ROOT / "tests/protocol/dtn/BundleTcpSession.test"
OID = "1.3.6.1.5.5.7"
ACTIVE = "BundleTcpSessionFixture.sensor.app[0].cla"
PASSIVE = "BundleTcpSessionFixture.receiver.app[0].cla"
AGENT = "BundleTcpSessionFixture.receiver.app[0].agent"


def openssl(*args, work):
    subprocess.run(["openssl", *args], cwd=work, stdout=subprocess.DEVNULL, check=True)


def create_ca(name, work):
    openssl("req", "-new", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-days", "1", "-subj", f"/CN={name}", "-addext", "basicConstraints=critical,CA:TRUE",
            "-addext", "keyUsage=critical,keyCertSign,cRLSign", "-keyout", f"{name}.key",
            "-out", f"{name}.pem", work=work)


def issue(name, node, work, bundle_security=True, *, issuer="test-ca", key_usage="digitalSignature",
          encoding="IA5", expired=False, extra_dns=None):
    openssl("req", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
            "-noenc", "-subj", f"/CN={name}", "-keyout", f"{name}.key", "-out", f"{name}.csr", work=work)
    purposes = f"serverAuth,clientAuth,{OID}.3.35" if bundle_security else "serverAuth,clientAuth"
    identities = (node,) if isinstance(node, str) else node
    names = ",".join(f"otherName:{OID}.8.11;{encoding}:{identity}" for identity in identities)
    if extra_dns:
        names += f",DNS:{extra_dns}"
    extensions = work / f"{name}.ext"
    fields = ["basicConstraints=critical,CA:FALSE"]
    if key_usage:
        fields.append(f"keyUsage=critical,{key_usage}")
    if bundle_security is not None:
        fields.append(f"extendedKeyUsage={purposes}")
    if names:
        fields.append(f"subjectAltName={names}")
    extensions.write_text("\n".join(fields) + "\n", encoding="utf-8")
    validity = ("-not_before", "200101000000Z", "-not_after", "200102000000Z") if expired else ("-days", "1")
    openssl("x509", "-req", *validity, "-in", f"{name}.csr", "-CA", f"{issuer}.pem",
            "-CAkey", f"{issuer}.key", "-CAcreateserial", "-extfile", extensions.name,
            "-out", f"{name}.pem", work=work)


def read_scalars(path):
    values = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("scalar "):
            _, module, name, value = shlex.split(line)
            values[module, name] = float(value)
    return values


def run_case(work, fixture, mode, name, source="source", sink="sink", source_ca="test-ca",
             active_tls=True, passive_tls=True, succeed=False, alternate_node=False):
    scalar_path = work / f"{name}.sca"
    ini = work / f"{name}.ini"
    overrides = [
        "[Config TlsControl]", f'output-scalar-file = "{scalar_path}"',
        # This control loads only the delivery probe. The session trace parses plaintext.
        "*.sensor.app[0].traceSender = false",
        "*.receiver.app[0].traceSender = false",
        f"*.receiver.app[0].delivery.expected = {int(succeed)}",
        "record-eventlog = false", "**.vector-recording = false",
    ]
    for host, enabled, certificate, ca in (("sensor", active_tls, source, source_ca),
                                           ("receiver", passive_tls, sink, "test-ca")):
        module = f"*.{host}.app[0].cla"
        overrides.extend((
            f"{module}.requireTls = {str(enabled).lower()}",
            f'{module}.tlsCaFile = "{work / (ca + ".pem")}"',
            f'{module}.tlsCertificateFile = "{work / (certificate + ".pem")}"',
            f'{module}.tlsKeyFile = "{work / (certificate + ".key")}"',
        ))
    if alternate_node:
        overrides.extend(('*.receiver.app[0].sourceEid = "dtn://other/"', '*.receiver.app[0].endpoint.role = "idle"'))
    ini.write_text("\n".join(overrides) + "\n", encoding="utf-8")
    command = [str(ROOT / "bin" / "ardora"), "-u", "Cmdenv", "-n", str(fixture), "-l", str(work / "probe" / "DeliveryProbe"),
               "-f", str(fixture / "omnetpp.ini"), "-f", str(ini), "-c", "TlsControl", "-r", "1",
               "--cmdenv-express-mode=true"]
    result = subprocess.run(command, cwd=work, text=True, capture_output=True,
                            env={**os.environ, "ARDORA_MODE": mode})
    if result.returncode:
        raise RuntimeError(f"{name} failed to run\n{result.stdout}\n{result.stderr}")
    scalars = read_scalars(scalar_path)
    assert scalars[AGENT, "delivered"] == succeed, name
    assert scalars[ACTIVE, "acknowledged"] == succeed, name
    if succeed:
        assert scalars[ACTIVE, "tlsHandshakes"] == scalars[PASSIVE, "tlsHandshakes"] == 1, name
        assert scalars[ACTIVE, "terminated"] == scalars[PASSIVE, "terminated"] == 1, name
        assert scalars[PASSIVE, "receivedSegments"] == 4, name
    else:
        assert scalars[ACTIVE, "started"] == 0 and scalars[PASSIVE, "started"] == alternate_node, name
        assert scalars[ACTIVE, "failed"] + scalars[PASSIVE, "failed"] >= 1, name
        if alternate_node:
            assert scalars[ACTIVE, "tlsHandshakes"] == scalars[PASSIVE, "tlsHandshakes"] == 1, name
    print(f"{mode}: {name} passed", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="inet-tcpcl-tls-") as directory:
        work = Path(directory)
        subprocess.run(["opp_test", "gen", "-w", str(work), str(FIXTURE)], check=True)
        fixture = work / FIXTURE.stem
        # Run 1 uses the registered consumer probe even on failed handshakes.
        probe = work / "probe"
        probe.mkdir()
        (probe / "delivery.cc").write_text('#include "BundleDeliveryProbe.h"\n', encoding="utf-8")
        subprocess.run(["opp_makemake", "--make-so", "-o", "DeliveryProbe", f"-I{FIXTURE.parent}",
                        f"-I{ROOT / 'src'}", f"-I{os.environ['INET_ROOT']}/src", "-DINET_IMPORT"],
                       cwd=probe, check=True)
        subprocess.run(["make", f"MODE={args.mode}"], cwd=probe, check=True)
        create_ca("test-ca", work)
        create_ca("untrusted-ca", work)
        issue("source", "dtn://sensor/", work)
        issue("sink", "dtn://sink/", work)
        issue("wrong-node", "dtn://unrelated/", work)
        issue("wrong-purpose", "dtn://sink/", work, bundle_security=False)
        def run(name, **options):
            run_case(work, fixture, args.mode, name, **options)

        run("mutual-tls", succeed=True)
        run("wrong-server-node", sink="wrong-node")
        run("wrong-client-node", source="wrong-node")
        run("untrusted-server", source_ca="untrusted-ca")
        run("wrong-extended-purpose", sink="wrong-purpose")
        run("cleartext-passive", passive_tls=False)
        run("cleartext-active", active_tls=False)
        run("wrong-session-node", alternate_node=True)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run TLS checks with Python assertions enabled")
    main()
