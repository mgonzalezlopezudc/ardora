"""Join standards decisions with scoped observations. Never infer a pass from a catalog link."""
import argparse
from collections import Counter, defaultdict
import csv
from hashlib import sha256
import os
from pathlib import Path
import re
import subprocess
import sys

from check_inventory import HERE, ROOT, decision_files, records
from check_standards import table
from support import reports

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

PROJECT = HERE.parents[2]
AUDIT = PROJECT / 'audit'
CAMPAIGN = AUDIT / 'campaign'
DTN = 'doc/project/evidence/model/dtn/'
TLS_PAIR = DTN + 'verify_tcpcl_tls.py'
TLS_PEER = DTN + 'verify_tcpcl_tls_peer.py'
# These drivers supply credentials and relay configuration that a bare
# opp_test invocation cannot reproduce. The indices follow driver order.
TLS_CASES = {
    TLS_PAIR: ('mutual-tls', 'wrong-server-node', 'wrong-client-node', 'untrusted-server',
               'wrong-extended-purpose', 'cleartext-passive', 'cleartext-active', 'wrong-session-node'),
    TLS_PEER: tuple(f'{role}-{case}' for role in ('active', 'passive')
                    for case in ('matched', 'normalized-ipn', 'mixed', 'chain', 'no-usage', 'other-dns',
                                 'wrong-session', 'missing-session', 'no-tls', 'wrong-certificate', 'non-node-uri',
                                 'missing-name', 'wrong-string', 'bad-uri', 'service', 'missing-intermediate',
                                 'expired', 'wrong-purpose', 'wrong-usage', 'both-incorrect', 'invalid-signature'))
              + ('active-smaller-mru', 'active-changed-credential')
              + tuple(f'{role}-{case}' for role in ('active', 'passive')
                      for case in ('path-authorized', 'path-non-ca', 'path-no-cert-sign', 'path-length-allowed',
                                   'path-length-exceeded', 'dns-name-allowed', 'dns-name-excluded',
                                   'noncritical-extension', 'critical-extension', 'not-yet-valid'))
              + tuple(f'{role}-{case}' for role in ('active', 'passive')
                      for case in ('empty-subject', 'subject-without-cn'))
              + tuple(f'{role}-{case}' for role in ('active', 'passive')
                      for case in ('cert-v3', 'cert-v1', 'cert-v2', 'role-purpose', 'opposite-purpose',
                                   'group-p256', 'group-x25519')),
}
ACOUSTIC = 'doc/project/evidence/model/acoustic/'
AODV = ACOUSTIC + 'verify_aodv_timers.py'
OLSR = ACOUSTIC + 'verify_olsr_comparison.sh'
DRIVER_CASES = {
    **TLS_CASES,
    AODV: ('AodvAcoustic', 'AodvDefaultTimers', 'AodvVoid'),
    OLSR: ('OlsrAcoustic', 'OlsrVoid', 'AodvMatched', 'AodvMatchedVoid', 'OlsrLoss'),
}
ROUTING_INPUTS = tuple('showcases/underwaterrouting/' + name for name in
                       ('omnetpp.ini', 'aodv.ini', 'UnderwaterRoutingComparison.ned'))
DRIVER_INPUTS = {
    AODV: ROUTING_INPUTS,
    OLSR: (*ROUTING_INPUTS, ACOUSTIC + 'OlsrIpv4WireProbe.cc', 'tests/ardora_jobs.py'),
    TLS_PAIR: ('tests/protocol/dtn/BundleTcpSession.test',),
    TLS_PEER: (TLS_PAIR, DTN + 'verify_tcpcl_framing.py', DTN + 'tcpcl-tls-relay.test'),
}


def selected_runs(text):
    """The campaign uses either General run zero or an explicit consecutive selection."""
    args = re.findall(r'^%extraargs:[ \t]*(.*)$', text, re.M)
    if not args or args == ['--cmdenv-event-banners=false']:
        # A General configuration can expand into several runs without -r.
        # Require an explicit selection so the ledger cannot silently count one.
        if re.search(r'^\s*[^#%\s][^\n]*=\s*[^\n]*\$\{\w+\s*=', text, re.M) or re.search(
                r'^Run statistics: total (?:[2-9]|[1-9]\d+)\b', text, re.M):
            raise ValueError('Campaign sweep needs an explicit run selection')
        return '0'
    if len(args) == 1:
        if args[0].strip() == '-r 0':
            return '0'
        match = re.fullmatch(r'-r 0\.\.([1-9][0-9]*)(?: --check-signals=true)?', args[0].strip())
        if match:
            return '0–' + match[1]
    raise ValueError(f'Unsupported campaign selection {args}')


def validate(observations):
    coverage = {row['statement']: row['protocol'] for row in records(HERE / 'catalog-coverage.csv')}
    edges = {(r['statement'], r['decision']) for r in records(HERE / 'catalog-links.csv')}
    assignments = defaultdict(set)
    for r in records(AUDIT / 'statement-features.csv'):
        assignments[r['statement']].add(r['feature'])
    procedures = {}
    for protocol in set(coverage.values()):
        for check, features, *_ in table(PROJECT / 'evidence/protocol' / protocol / 'checks.md', 'Check'):
            procedures[protocol, check] = {f.strip() for f in features.split(',')}
    ledger = {(r['protocol'], r['check'], r['fixture'], r['runs']) for r in records(AUDIT / 'check-fixtures.csv')}
    known = {r['fixture'] for r in records(AUDIT / 'fixtures.csv')} | set(DRIVER_CASES)
    seen = set()
    for r in observations:
        fixture, check, statement = r['fixture'], r['check'], r['statement']
        protocol = coverage.get(statement)
        if fixture not in known or not assignments[statement].intersection(procedures.get((protocol, check), set())):
            raise ValueError(f'No statement/feature/check/fixture path for {statement} {check} {fixture}')
        if fixture in DRIVER_CASES:
            selected = f'0–{len(DRIVER_CASES[fixture]) - 1}'
            expected = {AODV: 'AC-C-AODV', OLSR: 'AC-C-OLSR'}.get(fixture, 'BP-C-TCP')
            if check != expected or r['selection'] != selected:
                family = 'TCPCL' if fixture in TLS_CASES else 'routing'
                raise ValueError(f'Expected the complete {family} driver suite for {fixture}')
        else:
            selected = selected_runs((ROOT / fixture).read_text())
        # The JANUS ledger historically gives the number of cases. Other profiles list run indices.
        count = int(selected.split('–')[-1]) + 1
        selection = r['selection']
        match = re.fullmatch(r'(0|[1-9][0-9]*)(?:–([1-9][0-9]*))?', selection)
        if not match or not int(match[1]) <= int(match[2] or match[1]) < count:
            raise ValueError(f'Invalid run range for {fixture}')
        runs = str(count) if protocol == 'janus' else selection
        if (protocol == 'janus' and selection != selected) or (protocol, check, fixture, runs) not in ledger:
            raise ValueError(f'Wrong run selection for {fixture} and {check}')
        if r['verdict'] not in {'verified', 'partial', 'failed'} or not r['scope'].strip() or not r['decisions'].split():
            raise ValueError(f'Missing evidence boundary for {fixture}')
        for key in r['decisions'].split():
            item = (statement, key, fixture)
            if (statement, key) not in edges or item in seen:
                raise ValueError(f'Unknown or repeated observation {item}')
            seen.add(item)
    if not seen:
        raise ValueError('Empty campaign')


def fingerprints(observations):
    """Pin fixture assertions and the local test helpers included by them."""
    pending = [ROOT / r['fixture'] for r in observations]
    files = set()
    while pending:
        path = pending.pop()
        if path in files:
            continue
        files.add(path)
        pending.extend(ROOT / dep for dep in DRIVER_INPUTS.get(path.relative_to(ROOT).as_posix(), ()))
        text = path.read_text()
        if path.suffix == '.test':
            # opp_test runs each case two directories below its suite.
            # Embedded scripts are already part of the .test digest.
            for script in re.findall(r'^%postrun-command:\s+python3 (\.\./\.\./\S+\.py)\b', text, re.M):
                validator = (path.parent / script[6:]).resolve()
                if not validator.is_relative_to(ROOT / 'tests'):
                    raise ValueError(f'External validation script: {script}')
                pending.append(validator)
            if re.search(r'^ned-path\s*=\s*(?:\.;)?\.\./\.\./fixture\s*$', text, re.M):
                pending.extend((path.parent / 'fixture').rglob('*.ned'))
        for header in re.findall(r'^\s*#include "([^"]+)"', text, re.M):
            candidate = (path.parent / header).resolve()
            if candidate.is_relative_to(ROOT / 'tests') and candidate.is_file():
                pending.append(candidate)
    return ''.join(f'{sha256(p.read_bytes()).hexdigest()}  {p.relative_to(ROOT)}\n' for p in sorted(files))


def register(observations):
    """Produce one row per source decision, retaining distinct profile-specific observations."""
    statements = defaultdict(list)
    for r in records(HERE / 'catalog-links.csv'):
        statements[r['decision']].append(r['statement'])
    features = defaultdict(set)
    checks = defaultdict(set)
    for r in records(HERE / 'catalog-coverage.csv'):
        features[r['statement']].add(r['feature'])
        checks[r['statement']].update(r['related_checks'].split())
    scope = {k: (r['status'], r['basis']) for r in records(HERE / 'applicability.csv')
             for k in r['decisions'].split()}
    original = {k: r for r in records(AUDIT / 'direct-requirements/assessment.csv') for k in r['decisions'].split()}
    followup = {r['decision']: r for r in records(CAMPAIGN / 'ais-follow-up.csv')}
    questions = {r['decision']: r['next_check'] for r in records(CAMPAIGN / 'source-questions.csv')}
    mandatory = {r['decision']: r['next_check'] for plan in ('mandatory-checks.csv', 'partial-checks.csv')
                 for r in records(CAMPAIGN / plan)}
    exclusions = {k: group['revisit_when'] for group in records(CAMPAIGN / 'exclusions.csv')
                  for k in group['decisions'].split()}
    tests = defaultdict(list)
    for r in observations:
        for key in r['decisions'].split():
            tests[key].append(r)
    for path in decision_files(HERE.parent):
        for r in records(path):
            key = r['id']
            status, basis = scope.get(key, ('mapped' if statements[key] else r['force'], ''))
            if tests[key]:
                verdict = ' / '.join(sorted({t['verdict'] for t in tests[key]}))
            else:
                verdict = {'outside': 'outside profile', 'conditional': 'conditional',
                           'unresolved': 'source question', 'informative': 'informative'}.get(status, 'pending review')
            prior = original.get(key, {})
            task = followup.get(key, {})
            yield dict(source=path.stem.split('-')[0], **r, disposition=status, basis=basis,
                       statements=' '.join(statements[key]),
                       features=' '.join(sorted({f for st in statements[key] for f in features[st]})),
                       related_checks=' '.join(sorted({c for st in statements[key] for c in checks[st]})),
                       campaign_verdict=verdict,
                       observations=' | '.join(f"{t['verdict']} {t['check']} {t['fixture']} [{t['selection']}] {t['scope']}" for t in tests[key]),
                       review_scope=task.get('scope', ''),
                       next_check=questions.get(key, mandatory.get(key, exclusions.get(key, task.get('next_check', '')))),
                       historical_evidence=prior.get('evidence', ''), historical_next_check=prior.get('next_check', ''))


def conditional_profiles(rows):
    """Group unmeasured conditions by source and applicability rationale for test planning."""
    groups = defaultdict(list)
    for row in rows:
        if row['campaign_verdict'] == 'conditional':
            groups[row['source'], row['basis']].append(row)
    result = []
    for (source, basis), entries in groups.items():
        counts = Counter(r['force'] for r in entries)
        result.append(dict(source=source, basis=basis, total=len(entries),
                           mandatory=counts['mandatory'], recommended=counts['recommended'],
                           permitted=counts['permitted'], definitions=counts['definition'],
                           mandatory_ids=' '.join(r['id'] for r in entries if r['force'] == 'mandatory'),
                           decisions=' '.join(r['id'] for r in entries)))
    return sorted(result, key=lambda r: (-r['mandatory'], -r['total'], r['source'], r['basis']))


def export(path, rows):
    with path.open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def check_tls_results(path, mode, text):
    pattern = rf'^{mode}: (\S+) passed$' if path == TLS_PAIR else r'^(\S+): passed$'
    if tuple(re.findall(pattern, text, re.M)) != TLS_CASES[path]:
        raise ValueError(f'{mode}: unexpected TCPCL case sequence for {path}')


def replay(paths, directory, jobs):
    """Record only successful executions against the active paired builds."""
    # Keep earlier observations intact if an attempted replay fails.
    directory.mkdir(parents=True, exist_ok=False)
    modes = ('release', 'debug')
    inputs = {path: sha256((ROOT / path).read_bytes()).hexdigest() for path in paths}
    native = [p for p in paths if p not in DRIVER_CASES]
    drivers = [p for p in paths if p in DRIVER_CASES]
    pinned = fingerprints([{'fixture': p} for p in paths])
    for mode in modes:
        output = directory / (mode + '.log')
        result = directory / (mode + '.csv')
        library = ROOT / 'src' / ('libARDORA_dbg.so' if mode == 'debug' else 'libARDORA.so')
        digest = sha256(library.read_bytes()).hexdigest()
        with output.open('w') as stream:
            if native:
                subprocess.run(['tests/run-test', '--jobs', str(jobs), *native], cwd=ROOT, check=True,
                               env=dict(os.environ, MODE=mode), stdout=stream, stderr=subprocess.STDOUT)
        passed = Counter(re.findall(r'^\*\*\* (\S+\.test): PASS$', output.read_text(), re.M))
        if passed != Counter(Path(p).name for p in native):
            raise ValueError(f'{mode}: unexpected native fixture set')
        for path in drivers:
            log = directory / f'{Path(path).stem}-{mode}.log'
            python = ['uv', 'run', '--with', 'cryptography', 'python3'] if path == TLS_PEER else [sys.executable]
            # A loaded debug build can spend more than eight seconds loading NED
            # files. Allow that startup cost without relaxing any exchange timeout.
            startup = ['--startup-timeout', '60'] if path == TLS_PEER else []
            command = ['bash', path, 'raw'] if path == OLSR else [*python, '-B', path, '--mode', mode, *startup]
            with log.open('w') as stream:
                subprocess.run(command, cwd=ROOT, check=True,
                               env=dict(os.environ, MODE=mode), stdout=stream, stderr=subprocess.STDOUT)
            text = log.read_text()
            if path in TLS_CASES:
                check_tls_results(path, mode, text)
            else:
                pattern = r'^(\w+): offered=9, delivered=\d+$' if path == OLSR else r'^(\w+): passed$'
                if tuple(re.findall(pattern, text, re.M)) != DRIVER_CASES[path]:
                    raise ValueError(f'{mode}: unexpected routing case sequence for {path}')
        if sha256(library.read_bytes()).hexdigest() != digest or fingerprints([{'fixture': p} for p in paths]) != pinned:
            raise ValueError(f'{mode}: library or campaign inputs changed during replay')
        rows = []
        for path, fingerprint in inputs.items():
            if sha256((ROOT / path).read_bytes()).hexdigest() != fingerprint:
                raise ValueError(f'{path} changed during replay')
            rows.append(dict(mode=mode, fixture=path, result='pass', fixture_sha256=fingerprint, library_sha256=digest))
        export(result, rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fingerprints', action='store_true', help='print current fixture and local helper hashes')
    parser.add_argument('--export', type=Path, help='write the current decision register')
    parser.add_argument('--support', type=Path, help='export implementation, evidence and action tables here')
    parser.add_argument('--conditional', type=Path, help='group conditional decisions by source and profile selection')
    parser.add_argument('--replay', type=Path, help='run both native modes and store logs and fingerprints here')
    add_jobs(parser)
    args = parser.parse_args()
    observations = records(CAMPAIGN / 'observations.csv')
    validate(observations)
    if args.fingerprints:
        print(fingerprints(observations), end='')
        return
    if (args.export or args.conditional or args.support) and fingerprints(observations) != (CAMPAIGN / 'inputs.sha256').read_text():
        raise ValueError('Campaign fixtures changed. Review measurements before exporting.')
    rows = list(register(observations))
    paths = sorted({r['fixture'] for r in observations})
    print(f'{len(rows)} decisions, {len(paths)} campaign fixtures')
    print(Counter(r['campaign_verdict'] for r in rows))
    if args.export:
        export(args.export, rows)
    if args.conditional:
        export(args.conditional, conditional_profiles(rows))
    if args.support:
        tables = reports(rows, observations)
        args.support.mkdir(parents=True, exist_ok=True)
        for name, items in tables.items():
            export(args.support / name, items)
    if args.replay:
        replay(paths, args.replay, args.jobs)


if __name__ == '__main__':
    main()
