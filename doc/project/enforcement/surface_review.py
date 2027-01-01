"""Export candidate evidence paths for mapped AIS and VDES decisions."""
import argparse
import csv
from collections import Counter, defaultdict
import json
from pathlib import Path
import subprocess

from campaign import AUDIT, CAMPAIGN, HERE, ROOT, export, fingerprints, records, register, validate
from support import DIRECTORY, index

PROTOCOLS = {'ais', 'vdes'}


def review_rows(observations, baseline_observations=None):
    coverage = defaultdict(list)
    for row in records(HERE / 'catalog-coverage.csv'):
        if row['protocol'] in PROTOCOLS:
            coverage[row['statement']].append(row)

    features = index(records(DIRECTORY / 'radio.csv'), 'feature', {
        row['feature'] for entries in coverage.values() for row in entries
    })
    for feature in features.values():
        for path in feature['sources'].split():
            if not (ROOT / path).is_file():
                raise ValueError(f'Missing production source: {path}')

    fixtures = defaultdict(list)
    for row in records(AUDIT / 'check-fixtures.csv'):
        protocol, check, path, runs = (row[key] for key in ('protocol', 'check', 'fixture', 'runs'))
        if protocol in PROTOCOLS:
            if not (ROOT / path).is_file():
                raise ValueError(f'Missing fixture: {path}')
            fixtures[protocol, check].append({'path': path, 'runs': runs})

    current = {row['id']: row for row in register(observations)}
    for decision in register(observations if baseline_observations is None else baseline_observations):
        if (decision['source'] not in PROTOCOLS or decision['disposition'] != 'mapped' or
                decision['campaign_verdict'] != 'pending review'):
            continue

        candidates = []
        for statement in decision['statements'].split():
            for mapping in coverage[statement]:
                feature = features[mapping['feature']]
                checks = {
                    check: fixtures[mapping['protocol'], check]
                    for check in mapping['related_checks'].split()
                }
                candidates.append(dict(statement=statement, feature=feature['feature'],
                                       production_sources=feature['sources'].split(),
                                       support=feature['support'], profile=feature['configuration'],
                                       profile_limit=feature['limit'], checks=checks))
        if not candidates or decision['observations']:
            raise ValueError(f"Unreconciled pending decision: {decision['id']}")

        result = current[decision['id']]
        yield dict(decision=decision['id'], source=decision['source'], clause=decision['clause'],
                   force=decision['force'], role=decision['role'], trigger=decision['trigger'],
                   requirement=decision['behavior'], qualification=decision['qualification'],
                   baseline_verdict=decision['campaign_verdict'],
                   campaign_verdict=result['campaign_verdict'], direct_observations=result['observations'],
                   production_candidate_count=len({p for link in candidates for p in link['production_sources']}),
                   fixture_candidate_count=len({fixture['path'] for link in candidates
                                                for run_group in link['checks'].values() for fixture in run_group}),
                   candidate_paths=json.dumps(candidates, ensure_ascii=False, separators=(',', ':')),
                   next_check=decision['next_check'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--baseline', help='Git revision of the campaign observations defining the pending cohort')
    args = parser.parse_args()
    observations = records(CAMPAIGN / 'observations.csv')
    if fingerprints(observations) != (CAMPAIGN / 'inputs.sha256').read_text():
        raise ValueError('Campaign fixtures changed. Review measurements before exporting.')
    radio_statements = {row['statement'] for row in records(HERE / 'catalog-coverage.csv')
                        if row['protocol'] in PROTOCOLS}
    validate([row for row in observations if row['statement'] in radio_statements])
    baseline = None
    if args.baseline:
        path = (CAMPAIGN / 'observations.csv').relative_to(ROOT).as_posix()
        snapshot = subprocess.check_output(['git', 'show', '--end-of-options', f'{args.baseline}:{path}'], cwd=ROOT, text=True)
        baseline = list(csv.DictReader(snapshot.splitlines(keepends=True)))
    rows = list(review_rows(observations, baseline))
    args.output.parent.mkdir(exist_ok=True, parents=True)
    export(args.output, rows)
    print(f"Mapped decisions pending at baseline: {dict(Counter(row['source'] for row in rows))}")


if __name__ == '__main__':
    main()
