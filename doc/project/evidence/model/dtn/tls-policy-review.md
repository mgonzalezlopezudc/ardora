# TCPCLv4 TLS policy review

TC4-063 and TC4-080 remain partial for the fixed-peer simulation profile.
Both TCPCL roles enforce the tested DNS and distinguished-name constraints.
Both reject a missing issuer-required policy. With `tlsCheckCrl` enabled,
both reject absent or out-of-date offline lists, an unauthorized list
signer, and a revoked leaf or issuer. The default leaves revocation
checking disabled. Mutual TLS 1.3 succeeds with ECDSA and RSA credentials.
Under the local default TLS settings, both roles negotiate AES-256-GCM
and show distinct key shares in two fresh simulation runs.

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
and simulation results. The [wire peer](verify_tcpcl_tls_peer.py) observes
actual connections. The separate context probe below measures local
settings without a connection.
[Adapter](../../../../../src/ardora/applications/dtn/tcpcl/BundleTcpCla.cc) ·
[TLS implementation](../../../../../src/ardora/applications/dtn/tcpcl/tls/BundleTcpTls.cc) ·
[Pinned RFC 9174 sources](../../standard/rfc/rfc9174/sources.csv) ·
[RFC 9174 §3.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-3.4)

## TC4-063 · PKIX certificate profile

| Rule and applicability | Evidence in this profile | Limit |
| --- | --- | --- |
| End certificate fields and extensions. Check issuer, subject, serial, validity encoding, signature fields and key identifiers on issued credentials. An empty Subject requires a critical SAN. A conforming CA includes the authority key identifier in normally issued certificates and the subject key identifier in CA certificates. [RFC 5280 §§4.1–4.2](https://www.rfc-editor.org/rfc/rfc5280.html#section-4) | Both roles present v3 leaves with the expected BundleEID SAN and accept valid empty and no-Common-Name subjects. Both reject v1/v2 leaves. The local-file loader checks that the private key matches the certificate. | The legacy leaves also lack BundleEID, so their wire rejection does not isolate the version check. File loading is no substitute for checking the issued credentials against the RFC 5280 profile. Strict X.509 verification is unset in the local context. Issuer fields, exact encoding and key-identifier behavior have no dedicated issued-certificate audit. |
| Certification path, CA authority, validity and critical extensions. [RFC 5280 §§4.2.1.9–4.2.1.10, 6.1](https://www.rfc-editor.org/rfc/rfc5280.html#section-6.1) | Both roles exercise a signed path to the configured root, an intermediate and its omission, bad signature, expired and future leaf dates, unauthorized CA, missing certificate-signing permission, path-length boundaries, permitted and excluded DNS and directory subtrees and unknown extension criticality. Rejected controls yield `bad_certificate` before SESS_INIT. | The directory control covers one ASCII organization prefix. The BundleEID is an `otherName` and needs separate evidence where a critical constraint applies. |
| Certificate usage and identity. Apply both extensions when present. Require `digitalSignature` when KeyUsage is present and `id-kp-bundleSecurity` when Extended Key Usage (EKU) is present under local policy. [RFC 5280 §§4.2.1.3, 4.2.1.12](https://www.rfc-editor.org/rfc/rfc5280.html#section-4.2.1.12) · [RFC 9174 §§4.4.2, 4.4.4.1, 4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.4.1) | Both roles accept omission of both usage extensions. They reject unsuitable KeyUsage or EKU, require the matching TLS role when role-purpose EKUs are supplied, and enforce the expected BundleEID before SESS_INIT. | The test CA issues NODE-ID. DNS and IP address identity fallback is outside this fixed-node policy. Positive and negative leaf usage results do not cover additional constraints imposed by a different issuer. |
| Certificate-policy processing. Certificate policy OIDs, mappings, explicit-policy constraints and `inhibitAnyPolicy` can affect path acceptance. [RFC 5280 §§4.2.1.4–4.2.1.5, 4.2.1.11, 4.2.1.14](https://www.rfc-editor.org/rfc/rfc5280.html#section-4.2.1.4) · [RFC 9618 §5](https://www.rfc-editor.org/rfc/rfc9618.html#section-5) | Both roles enforce the tested issuer constraint using an initial policy set of `anyPolicy`. | Policy mappings, inhibition and RFC 9618 policy-graph results remain untested. |
| Revocation status for each certificate in the path. PKIX can use a certificate revocation list (CRL), another status source or an out-of-band mechanism. TCPCL requires checking an advertised Online Certificate Status Protocol (OCSP) URL when OCSP is enabled and separately recommends enabling OCSP. [RFC 5280 §§6.1.3, 6.3.3](https://www.rfc-editor.org/rfc/rfc5280.html#section-6.3.3) · [RFC 9174 §§4.4.4.1, 4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.4.1) | With `tlsCheckCrl=true`, both roles check the configured PEM lists for the leaf and its issuer. Missing, expired and future lists, unauthorized CRL signing, and revoked certificates prevent session initialization. OCSP is disabled. | The OCSP-specific trigger is inactive. Other ways of sourcing and processing revocation status remain open. Short validity alone does not establish RFC 9608 processing or a substitute revocation policy. |

The [RFC Editor list of RFC 5280 updates](https://www.rfc-editor.org/info/rfc5280/)
includes the following changes relevant to the profile decision.

| Update | Effect on this profile |
| --- | --- |
| [RFC 6818 §§2–5](https://www.rfc-editor.org/rfc/rfc6818.html#section-2) | Distinguishes trust-anchor information from a validated path and clarifies use of self-signed trust anchors. This matters for the explicitly trusted root. Its policy-qualifier encoding changes apply if a CA uses explicitText. Current internationalized name rules are in RFCs 9549 and 9598. |
| [RFC 9549 §2](https://www.rfc-editor.org/rfc/rfc9549.html#section-2) and [RFC 9598 §§3–6](https://www.rfc-editor.org/rfc/rfc9598.html#section-3) | Update internationalized DNS, distinguished-name and email handling. They supersede RFCs 8399 and 8398, respectively. Test identities use ASCII BundleEIDs, Subjects and DNS controls, so internationalized names and their constraints were not exercised. |
| [RFC 9608 §§2–4](https://www.rfc-editor.org/rfc/rfc9608.html#section-2) | Defines the signed-leaf `noRevAvail` extension and the conditions for skipping its revocation check. The fixture leaves do not carry it. |
| [RFC 9618 §5](https://www.rfc-editor.org/rfc/rfc9618.html#section-5) | Replaces the certificate-policy algorithm with one intended to preserve the same validation results. Compare policy behavior on the linked implementation before claiming policy-qualified paths. |
| [RFC 9925 §4](https://www.rfc-editor.org/rfc/rfc9925.html#section-4) | Requires signature verification to reject an unsigned-certificate placeholder in the certification path. The current profile uses signed paths. The invalid-signature control does not exercise this particular algorithm identifier. |
| [RFC 10007 §4](https://www.rfc-editor.org/rfc/rfc10007.html#section-4) | If CRLs are used, a v3 CRL issuer certificate must contain KeyUsage with `cRLSign` asserted. The current lists pass with an authorized intermediate. Cases 109 and 114 reject the same issuer key with KeyUsage present and `cRLSign` unset. A v3 CRL issuer that omits KeyUsage entirely remains outside this control. |

### Policy and status controls

The [independent peer](verify_tcpcl_tls_peer.py) presents the server
certificate to the active adapter and the client certificate to the
passive adapter. It first verifies each path with the corresponding
OpenSSL purpose and only the test trust file. Cases 89–96, 98–105,
107–109 and 112–114 compare those results with the actual TLS and TCPCL
exchanges.
The driver runs `openssl verify` with and without the corresponding flags before comparing adapter behavior.

| Active / passive case | Test input | OpenSSL result | Adapter result |
| --- | --- | --- | --- |
| 89 / 98 and 90 / 99 | A critical `directoryName` constraint permits the subject prefix `O=TCPCL peer`. The second issuer also excludes it. The leaf and BundleEID stay fixed. | Default verification accepts the first and reports an excluded subtree for the second. | Transfer completes for the permitted name. Exclusion yields `bad_certificate` and TCP closure before SESS_INIT. |
| 91 / 100 and 92 / 101 | The intermediate asserts policy `1.3.6.1.4.1.32473.2` and critical `requireExplicitPolicy=0`. The leaf carries that policy or omits it. | Default verification accepts both. With `-policy_check -policy anyPolicy`, only omission yields `no explicit policy`. | Only the matching leaf completes a transfer. Omission produces `bad_certificate`. |
| 93 / 102, 94 / 103 and 95 / 104 | The root and intermediate sign current CRLs in the adapter's PEM trust file. For the same chain, the lists cover no revocations, a revoked leaf and a revoked intermediate in turn. | Defaults accept all three. With `-crl_check_all`, the clear path succeeds and the other two fail with error 23 at depths 0 and 1 respectively. | With `tlsCheckCrl=true`, only the clear path completes a transfer. Both revoked paths produce `bad_certificate`. |
| 96 / 105 | The trust file contains the root without the lists. | The default path succeeds. The list check reports a missing CRL. | Both roles reject the peer before SESS_INIT with list checking enabled. |
| 107 / 112 and 108 / 113 | The leaf CRL's `nextUpdate` is one hour in the past or its `thisUpdate` is one hour in the future. The root's CRL is current in both cases. | The default path succeeds. With `-crl_check_all`, the leaf check reports error 12 for expiration and error 11 for the future list. | Both roles send `bad_certificate` before SESS_INIT. |
| 109 / 114 | The current CRL is signed with the intermediate's existing private key. The intermediate certificate still permits certificate signing, but its KeyUsage omits `cRLSign`. | The default path succeeds. With `-crl_check_all`, the leaf check reports error 35 for missing CRL signing permission. | Both roles send `bad_certificate` before SESS_INIT. |

Before enabling these checks the adapter accepted both the missing
policy and revoked paths. Enabling policy processing with an empty
initial set also rejected the matching leaf in the explicit-policy case.
The adapter starts with `anyPolicy` so the issuer can restrict acceptable
policies without imposing a local policy identifier. The tests use
offline lists. They exercise neither status retrieval nor OCSP.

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
| Cipher suites, forward secrecy and key sizes. AES-128-GCM is required. AES-256-GCM and ChaCha20-Poly1305 are recommended. P-256 is required and X25519 recommended for key agreement. The BCP also sets minimum key sizes for RSA, ECDH and finite-field DH where used. [RFC 9325 §§4.1, 4.3–4.6](https://www.rfc-editor.org/rfc/rfc9325.html#section-4) · [RFC 9846 §9.1](https://www.rfc-editor.org/rfc/rfc9846.html#section-9.1) | The local library lists all three suites. Both roles negotiated AES-256-GCM with P-256 (`0x0017`), X25519 (`0x001d`) and X25519MLKEM768 (`0x11ec`). The context inherits OpenSSL security level 2, which enforces the documented 2,048-bit RSA and DH and 224-bit ECC floors and excludes SHA-1 and MD5 when that callback evaluates signatures. [OpenSSL security levels](https://docs.openssl.org/3.5/man3/SSL_CTX_set_security_level/#default-callback-behaviour) · [RFC 10024 §7.1](https://www.rfc-editor.org/rfc/rfc10024.html#section-7.1) | Cases 83–84 and 86–87 negotiate AES-128-GCM and ChaCha20-Poly1305 with group `0x11ec` using per-process `OPENSSL_CONF` settings. Cases 110–111 and 115–116 negotiate AES-256-GCM and group `0x11ec` under the local defaults. They sample one pair of peer configurations and leave default selection under other peer offers open. The group and signature inventories include library capabilities, with actual selection subject to context policy and peer offers. Cases 97 and 106 cover RSA signatures under the local defaults. They leave other signature and group combinations open. |
| Resumption, 0-RTT early data, compression and post-handshake authentication. [RFC 9325 §§3.3–3.6, 3.10](https://www.rfc-editor.org/rfc/rfc9325.html#section-3.3) | The adapter disables session caching and tickets, uses no pre-shared keys, and gates TCPCL on the completed initial handshake. Maximum early data is zero in the local context. TLS 1.3 excludes TLS record compression. The adapter does not request post-handshake authentication. | Ticket key rotation and early-data handling are inactive in this profile. The restart cases exercise a new handshake and credential evaluation. They do not measure key rollover on a long-lived TLS connection. |
| SNI, application-layer protocol negotiation (ALPN) and identity scope. [RFC 9325 §§3.7–3.9, 7.1](https://www.rfc-editor.org/rfc/rfc9325.html#section-3.7) · [RFC 9174 §§4.4.3–4.4.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.3) | The adapter uses a dedicated TCPCL listener per peer policy, an expected BP NODE-ID, and no DNS-based reference identifier in the fixtures. OpenSSL supports ALPN, but the adapter configures no ALPN offer or selection. | DNS-based SNI and ALPN negotiation are unexercised. BCP 195's library ALPN capability requirement is distinct from deployment guidance for negotiated ALPN and shared services. |
| Key use limits and fresh ephemeral key shares. [RFC 9325 §4.4](https://www.rfc-editor.org/rfc/rfc9325.html#section-4.4) · [RFC 9846 §§4.3.8, 5.5](https://www.rfc-editor.org/rfc/rfc9846.html#section-5.5) | The adapter delegates TLS key management and record encryption to OpenSSL. The cases transfer short bundles and observe closure alerts. | Two separate simulation runs per role produce different key-share values for the same selected group. Reuse across connections in one process, other groups, and rekeying or closure before a record-key use limit remain open. |

Cases 97 and 106 use 2,048-bit RSA keys for the intermediate and
both leaves under the existing ECDSA trust anchor. The driver checks
each leaf's RSA PKCS#1 v1.5 signature algorithm with SHA-256. It then
reads both TLS 1.3 CertificateVerify messages through the peer's
handshake callback and requires `rsa_pss_rsae_sha256` (`0x0804`) in
each direction before reporting a pass. These cases complete the
bundle transfer without a per-process signature override.

Cases 110–111 and 115–116 repeat the successful default-policy transfer
twice per role in fresh processes. The independent peer reads ARDORA's
key-share bytes for the negotiated group from the final ClientHello
when ARDORA is active and from the final ServerHello when it is passive.
It requires different byte strings for the two connections in each
role. These observations cover the full transmitted share in group
`0x11ec` under the local OpenSSL configuration.
[RFC 9846 §4.3.8](https://www.rfc-editor.org/rfc/rfc9846.html#section-4.3.8)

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
cache disabled, zero early data and X.509 context flags `0x80` with offline list checking disabled.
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
    X509_VERIFY_PARAM *params = SSL_CTX_get0_param(ctx);
    if (!X509_VERIFY_PARAM_set_flags(params, X509_V_FLAG_POLICY_CHECK) ||
        !X509_VERIFY_PARAM_add0_policy(params, OBJ_dup(OBJ_nid2obj(NID_any_policy))))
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
   chain against the RFC 5280 fields and issuance rules. Check policy
   mapping and inhibition, and exercise a v3 CRL signer with KeyUsage
   omitted under RFC 10007. Evaluate any use of RFC 9608 separately.
2. For TC4-080, record the effective OpenSSL package, provider and policy
   alongside each paired run. In both roles, vary peer offers under the
   adapter's defaults to measure suite selection and the applicable
   signature and group combinations.
3. For TC4-080, establish the linked library's RFC 9846 coverage for
   key-share freshness across connections in a single process and for
   record-key limits. Test DNS-based SNI or shared-listener ALPN if the
   configured simulation starts using those features.
