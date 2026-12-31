# TCPCLv4 TLS policy review

TC4-063 and TC4-080 remain partial for the fixed-peer simulation profile. Both TCPCL roles have evidence for mutual TLS 1.3, a
configured trust anchor, the expected bundle node identity and three
key agreement groups. The certificate evidence leaves policy constraints
and revocation status open. The TLS evidence covers three negotiated cipher
suites and depends on the OpenSSL settings of the simulation environment.
[Requirement catalog](../../standard/rfc/rfc9174/requirements/tcpcl-contact.csv) ·
[Paired campaign](mandatory.md#paired-tls-evidence) ·
[Certificate and negotiation controls](tcpclv4-qualification.md#certificate-path-and-subject-controls) ·
[RFC 9174 §§4.4.2–4.4.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.2)

The profile under review enables `requireTls` on a fixed-peer TCPCL
adapter. Each endpoint loads a PEM trust-anchor file, its certificate
chain and its private key. The TLS connection runs over simulated TCP
using OpenSSL memory BIOs. The peer must present a certificate for the
configured BP node and advertise that node in SESS_INIT. The fixtures
use simulated module addresses and a private test CA that issues
BundleEIDs. The review
uses current RFC Editor references as of 31 December 2026, the locally
pinned January 2022 RFC 9174 text (printed pages 25–28), source inspection
and existing debug and release logs. The new OpenSSL measurements query
local settings without establishing a connection.
[Adapter](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc) ·
[TLS implementation](../../../../../src/ardora/applications/dtn/tcpcl/tls/BundleTcpTls.cc) ·
[Pinned RFC 9174 sources](../../standard/rfc/rfc9174/sources.csv) ·
[RFC 9174 §3.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-3.4)

## TC4-063 · PKIX certificate profile

| Rule and applicability | Evidence in this profile | Limit |
| --- | --- | --- |
| End certificate fields and extensions. Check issuer, subject, serial, validity encoding, signature fields and key identifiers on issued credentials. An empty Subject requires a critical SAN. A conforming CA includes the authority key identifier in normally issued certificates and the subject key identifier in CA certificates. [RFC 5280 §§4.1–4.2](https://www.rfc-editor.org/rfc/rfc5280.html#section-4) | Both roles present v3 leaves with the expected BundleEID SAN and accept valid empty and no-Common-Name subjects. Both reject v1/v2 leaves. The local-file loader checks that the private key matches the certificate. | The legacy leaves also lack BundleEID, so their wire rejection does not isolate the version check. File loading is no substitute for checking the issued credentials against the RFC 5280 profile. Strict X.509 verification is unset in the local context. Issuer fields, exact encoding and key-identifier behavior have no dedicated issued-certificate audit. |
| Certification path, CA authority, validity and critical extensions. [RFC 5280 §§4.2.1.9–4.2.1.10, 6.1](https://www.rfc-editor.org/rfc/rfc5280.html#section-6.1) | Both roles exercise a signed path to the configured root, an intermediate and its omission, bad signature, expired and future leaf dates, unauthorized CA, missing certificate-signing permission, path-length boundaries, a permitted/excluded DNS subtree and unknown extension criticality. Rejected controls yield `bad_certificate` before SESS_INIT. | DNS subtree coverage leaves required processing of `directoryName` constraints open. Verify the handling of matching names subject to critical constraints, including unsupported name forms where relevant. The BundleEID is an `otherName` and needs separate evidence where a critical constraint applies. |
| Certificate usage and identity. Apply both extensions when present. Require `digitalSignature` when KeyUsage is present and `id-kp-bundleSecurity` when Extended Key Usage (EKU) is present under local policy. [RFC 5280 §§4.2.1.3, 4.2.1.12](https://www.rfc-editor.org/rfc/rfc5280.html#section-4.2.1.12) · [RFC 9174 §§4.4.2, 4.4.4.1, 4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.4.1) | Both roles accept omission of both usage extensions. They reject unsuitable KeyUsage or EKU, require the matching TLS role when role-purpose EKUs are supplied, and enforce the expected BundleEID before SESS_INIT. | The tests use ECDSA credentials and a CA that issues NODE-ID. DNS and IP address identity fallback is outside this fixed-node policy. Positive and negative leaf usage results do not cover additional constraints imposed by a different issuer. |
| Certificate-policy processing. Certificate policy OIDs, mappings, explicit-policy constraints and `inhibitAnyPolicy` can affect path acceptance. [RFC 5280 §§4.2.1.4–4.2.1.5, 4.2.1.11, 4.2.1.14](https://www.rfc-editor.org/rfc/rfc5280.html#section-4.2.1.4) · [RFC 9618 §5](https://www.rfc-editor.org/rfc/rfc9618.html#section-5) | The CA and leaf fixtures select no certificate policy, and the adapter sets no OpenSSL policy-check flag. The local context confirms that default. | There is no evidence for enforcement of an issuer's explicit-policy requirement, policy mappings, or policy-graph results under RFC 9618. |
| Revocation status for each certificate in the path. PKIX can use a certificate revocation list (CRL), another status source or an out-of-band mechanism. TCPCL requires checking an advertised Online Certificate Status Protocol (OCSP) URL when OCSP is enabled and separately recommends enabling OCSP. [RFC 5280 §6.1.3](https://www.rfc-editor.org/rfc/rfc5280.html#section-6.1.3) · [RFC 9174 §§4.4.4.1, 4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.4.1) | The adapter configures neither CRL nor OCSP verification. The one-day fixture credentials bound validity, and no revocation status mechanism is evidenced. | The OCSP-specific trigger is inactive. The broader PKIX status check is still open. Short validity alone does not establish RFC 9608 processing or a substitute revocation policy. |

The [RFC Editor list of RFC 5280 updates](https://www.rfc-editor.org/info/rfc5280/)
includes the following changes relevant to the profile decision.

| Update | Effect on this profile |
| --- | --- |
| [RFC 6818 §§2–5](https://www.rfc-editor.org/rfc/rfc6818.html#section-2) | Distinguishes trust-anchor information from a validated path and clarifies use of self-signed trust anchors. This matters for the explicitly trusted root. Its policy-qualifier encoding changes apply if a CA uses explicitText. Current internationalized name rules are in RFCs 9549 and 9598. |
| [RFC 9549 §2](https://www.rfc-editor.org/rfc/rfc9549.html#section-2) and [RFC 9598 §§3–6](https://www.rfc-editor.org/rfc/rfc9598.html#section-3) | Update internationalized DNS, distinguished-name and email handling. They supersede RFCs 8399 and 8398, respectively. Test identities use ASCII BundleEIDs, Subjects and DNS controls, so internationalized names and their constraints were not exercised. |
| [RFC 9608 §§2–4](https://www.rfc-editor.org/rfc/rfc9608.html#section-2) | Defines the signed-leaf `noRevAvail` extension and the conditions for skipping its revocation check. The fixture leaves do not carry it. |
| [RFC 9618 §5](https://www.rfc-editor.org/rfc/rfc9618.html#section-5) | Replaces the certificate-policy algorithm with one intended to preserve the same validation results. Compare policy behavior on the linked implementation before claiming policy-qualified paths. |
| [RFC 9925 §4](https://www.rfc-editor.org/rfc/rfc9925.html#section-4) | Requires signature verification to reject an unsigned-certificate placeholder in the certification path. The current profile uses signed paths. The invalid-signature control does not exercise this particular algorithm identifier. |
| [RFC 10007 §4](https://www.rfc-editor.org/rfc/rfc10007.html#section-4) | If CRLs are used, a v3 CRL issuer certificate must contain KeyUsage with `cRLSign` asserted. The current profile performs no CRL checks. |

## TC4-080 · BCP 195 negotiation

RFC 9174 incorporates updates and successors in BCP 195. Its current
series contains RFCs 8996, 9325 and 9852. RFC 9325 obsoletes the cited
RFC 7525. RFC 9852 updates the version guidance for new protocols, with
TLS 1.3 as default and TLS 1.2 as an optional nondefault choice where
deployment warrants it. The fixed simulation profile uses a TLS 1.3
minimum. This is a profile choice with no TCPCL-wide claim about TLS
1.2 interoperability. RFC 10015 also updates RFC 9325 and applies to
TLS/DTLS 1.2 key exchange. RFC 9846 obsoletes RFC 8446 and preserves the
baseline suite, signature and group requirements in §9.1.
[BCP 195](https://www.rfc-editor.org/info/bcp195/) ·
[RFC 9325 updates](https://www.rfc-editor.org/info/rfc9325/) ·
[RFC 9852 §§4–5](https://www.rfc-editor.org/rfc/rfc9852.html#section-4) ·
[RFC 10015](https://www.rfc-editor.org/rfc/rfc10015.html) ·
[RFC 9846 §§1.2, 9.1](https://www.rfc-editor.org/rfc/rfc9846.html#section-9.1)

| Rule and applicability | Evidence in this profile | Limit |
| --- | --- | --- |
| TLS version floor and required protection. [RFC 8996 §§4–5](https://www.rfc-editor.org/rfc/rfc8996.html#section-4) · [RFC 9325 §§3.1–3.2](https://www.rfc-editor.org/rfc/rfc9325.html#section-3.1) | `TLS1_3_VERSION` is set as the minimum in both roles. Both roles close when the peer declines CAN_TLS. With CAN_TLS set, cases 85 and 88 also close before SESS_INIT when the peer permits only TLS 1.2. | TLS 1.2 renegotiation, legacy cipher mechanisms and DTLS are outside this profile. |
| Cipher suites, forward secrecy and key sizes. AES-128-GCM is required. AES-256-GCM and ChaCha20-Poly1305 are recommended. P-256 is required and X25519 recommended for key agreement. The BCP also sets minimum key sizes for RSA, ECDH and finite-field DH where used. [RFC 9325 §§4.1, 4.3–4.6](https://www.rfc-editor.org/rfc/rfc9325.html#section-4) · [RFC 9846 §9.1](https://www.rfc-editor.org/rfc/rfc9846.html#section-9.1) | The local library lists all three suites. Both roles negotiated AES-256-GCM with P-256 (`0x0017`), X25519 (`0x001d`) and X25519MLKEM768 (`0x11ec`). The context inherits OpenSSL security level 2, which enforces the documented 2,048-bit RSA and DH and 224-bit ECC floors and excludes SHA-1 and MD5 when that callback evaluates signatures. [OpenSSL security levels](https://docs.openssl.org/3.5/man3/SSL_CTX_set_security_level/#default-callback-behaviour) · [RFC 10024 §7.1](https://www.rfc-editor.org/rfc/rfc10024.html#section-7.1) | Cases 83–84 and 86–87 negotiate AES-128-GCM and ChaCha20-Poly1305 with group `0x11ec` using per-process `OPENSSL_CONF` settings. These forced choices leave default preferences untested for those suites. The group and signature inventories include library capabilities, with actual selection subject to context policy and peer offers. The fixture uses ECDSA P-256. It leaves the required RSA/SHA-256 certificate and RSA-PSS/SHA-256 CertificateVerify paths untested. |
| Resumption, 0-RTT early data, compression and post-handshake authentication. [RFC 9325 §§3.3–3.6, 3.10](https://www.rfc-editor.org/rfc/rfc9325.html#section-3.3) | The adapter disables session caching and tickets, uses no pre-shared keys, and gates TCPCL on the completed initial handshake. Maximum early data is zero in the local context. TLS 1.3 excludes TLS record compression. The adapter does not request post-handshake authentication. | Ticket key rotation and early-data handling are inactive in this profile. The restart cases exercise a new handshake and credential evaluation. They do not measure key rollover on a long-lived TLS connection. |
| SNI, application-layer protocol negotiation (ALPN) and identity scope. [RFC 9325 §§3.7–3.9, 7.1](https://www.rfc-editor.org/rfc/rfc9325.html#section-3.7) · [RFC 9174 §§4.4.3–4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.3) | The adapter uses a dedicated TCPCL listener per peer policy, an expected BP NODE-ID, and no DNS-based reference identifier in the fixtures. OpenSSL supports ALPN, but the adapter configures no ALPN offer or selection. | DNS-based SNI and ALPN negotiation are unexercised. BCP 195's library ALPN capability requirement is distinct from deployment guidance for negotiated ALPN and shared services. |
| Key use limits and fresh ephemeral key shares. [RFC 9325 §4.4](https://www.rfc-editor.org/rfc/rfc9325.html#section-4.4) · [RFC 9846 §§4.3.8, 5.5](https://www.rfc-editor.org/rfc/rfc9846.html#section-5.5) | The adapter delegates TLS key management and record encryption to OpenSSL. The cases transfer short bundles and observe closure alerts. | The available observations cover neither key-share freshness across connections nor rekeying or closure before a record-key use limit. RFC 9846 tightens these library requirements. |

## Local reproduction

From the checkout root, the following commands resolve the linked
libraries and list the default provider's TLS capabilities. This
workstation reports OpenSSL 3.5.5, package `3.5.5-1ubuntu3.8`, with
both ARDORA build modes resolving to the system `libssl.so.3` and
`libcrypto.so.3`. Recheck under the environment used to launch the
simulation if provider or configuration settings differ.

```sh
ldd src/libARDORA.so | rg 'libssl|libcrypto'
ldd src/libARDORA_dbg.so | rg 'libssl|libcrypto'
openssl version -a
openssl list -providers
openssl ciphers -s -tls1_3 -v
openssl list -tls-groups -tls1_3
openssl list -tls-signature-algorithms
```

The following local check mirrors the adapter's protocol floor, session
cache and ticket settings on an OpenSSL context without loading
credentials or creating a connection. It prints minimum `0x304`
(TLS 1.3), maximum `0x0` (library maximum), security level 2, no tickets,
cache disabled, zero early data and X.509 context flags `0x0`.
[OpenSSL X.509 verification flags](https://docs.openssl.org/3.5/man3/X509_VERIFY_PARAM_set_flags/#verification-flags)

```sh
mkdir -p out/tls-review
export TMPDIR="$PWD/out/tls-review"
cc -Wall -Wextra -Werror -x c - -o "$TMPDIR/context" $(pkg-config --cflags --libs openssl) <<'C'
#include <stdio.h>
#include <openssl/ssl.h>

int main(void)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_method());
    if (ctx == NULL || !SSL_CTX_set_min_proto_version(ctx, TLS1_3_VERSION))
        return 1;
    SSL_CTX_set_session_cache_mode(ctx, SSL_SESS_CACHE_OFF);
    if (!SSL_CTX_set_num_tickets(ctx, 0))
        return 1;
    printf("TLS version min=0x%lx max=0x%lx, security level=%d\n",
           SSL_CTX_get_min_proto_version(ctx), SSL_CTX_get_max_proto_version(ctx),
           SSL_CTX_get_security_level(ctx));
    printf("tickets=%zu cache=%ld max_early_data=%u\n",
           SSL_CTX_get_num_tickets(ctx), SSL_CTX_get_session_cache_mode(ctx),
           SSL_CTX_get_max_early_data(ctx));
    printf("X.509 flags=0x%lx\n",
           X509_VERIFY_PARAM_get_flags(SSL_CTX_get0_param(ctx)));
    SSL_CTX_free(ctx);
    return 0;
}
C
"$TMPDIR/context"
```

## Evidence to collect next

1. For TC4-063, audit the two emitted leaf certificates and their issuing
   chain against the RFC 5280 fields and issuance rules. Document the
   simulation's revocation-status policy and qualify it against RFC 5280,
   RFC 9608 or RFC 10007 as applicable. Include explicit certificate-policy
   and `directoryName` constraint decisions in both roles.
2. For TC4-080, record the effective OpenSSL package, provider and policy
   alongside each paired run. In both roles, check RSA signature support,
   peer-driven suite selection under defaults and the applicable
   signature and group combinations.
3. For TC4-080, establish the linked library's RFC 9846 coverage for
   fresh key shares and record-key limits. Treat DNS-based SNI or shared
   listener ALPN as separate coverage if the configured simulation
   starts using those features.
