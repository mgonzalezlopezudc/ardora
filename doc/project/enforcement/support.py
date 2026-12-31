"""Join implementation boundaries to the campaign without transferring verdicts between features."""
from collections import defaultdict

from check_inventory import HERE, ROOT, records

DIRECTORY = HERE.parents[1] / 'conformance'
DEPENDENCIES = {'interpretation', 'profile', 'instrumentation', 'implementation',
                'deployment', 'peer', 'policy', 'evidence'}


def index(rows, field, expected):
    result = {}
    for row in rows:
        key = row[field]
        if key in result or key not in expected:
            raise ValueError(f'Unexpected or repeated {field}: {key}')
        result[key] = row
    if missing := expected - result.keys():
        raise ValueError(f'Missing {field}: {sorted(missing)}')
    return result


def implementations(directory, expected):
    rows = (row for name in ('radio', 'underwater', 'dtn') for row in records(directory / f'{name}.csv'))
    features = index(rows, 'feature', expected)
    for key, row in features.items():
        if row['support'] not in {'implemented', 'limited', 'external', 'absent'} or not all(
                row[field].strip() for field in ('configuration', 'capability', 'limit', 'next_check')):
            raise ValueError(f'Incomplete support record for {key}')
        paths = row['sources'].split()
        if row['support'] in {'implemented', 'limited'} and not any(p.startswith('src/ardora/') for p in paths):
            raise ValueError(f'Missing production source for {key}')
        for path in paths:
            source = (ROOT / path).resolve()
            if not source.is_relative_to(ROOT) or not source.is_file() or source.relative_to(ROOT).as_posix() != path:
                raise ValueError(f'Invalid source for {key}: {path}')
    return features


def priority(row):
    return (row['disposition'] in {'review', 'unresolved'} or
            row['force'] == 'mandatory' and row['campaign_verdict'] not in {'verified', 'outside profile'})


def reports(rows, observations, directory=DIRECTORY):
    coverage = records(HERE / 'catalog-coverage.csv')
    features = implementations(directory, {r['feature'] for r in coverage})
    priorities = index(records(directory / 'priorities.csv'), 'decision', {r['id'] for r in rows if priority(r)})
    for key, item in priorities.items():
        if item['dependency'] not in DEPENDENCIES or item['area'] not in {*features, 'scope'}:
            raise ValueError(f'Invalid priority for {key}')

    # A statement can span several features. Only the procedure actually
    # exercised by an observation can connect it to a particular feature.
    paths = defaultdict(set)
    statements = defaultdict(set)
    for entry in coverage:
        feature = entry['feature']
        statements[feature].add(entry['statement'])
        for check in entry['related_checks'].split():
            paths[entry['statement'], check].add(feature)
    direct = defaultdict(set)
    evidence = []
    for obs in observations:
        matches = paths[obs['statement'], obs['check']]
        if len(matches) != 1:
            raise ValueError(f"Expected one feature for {obs['statement']} and {obs['check']}")
        feature = next(iter(matches))
        for key in obs['decisions'].split():
            direct[feature].add(key)
            evidence.append(dict(decision=key, feature=feature,
                                 **{k: v for k, v in obs.items() if k != 'decisions'}))

    selected = defaultdict(set)
    mapping = []
    actions = []
    for row in rows:
        key = row['id']
        for feature in row['features'].split():
            selected[feature].add(key)
            linked = statements[feature].intersection(row['statements'].split())
            mapping.append(dict(decision=key, feature=feature, statements=' '.join(sorted(linked)),
                                support=features[feature]['support'], force=row['force'],
                                observation='direct' if key in direct[feature] else 'unlinked'))
        if key in priorities or row['disposition'] == 'mapped' and row['campaign_verdict'] != 'verified':
            task = priorities.get(key, {})
            action = dict(row, area=task.get('area', ''), dependency=task.get('dependency', ''))
            if row['disposition'] == 'review' and not row['next_check']:
                action['next_check'] = row['basis']
            actions.append(action)
    summary = []
    for key, feature in sorted(features.items()):
        summary.append(dict(**feature, statements=' '.join(sorted(statements[key])),
                            mapped=len(selected[key]), observed=len(direct[key]),
                            without_direct_observation=' '.join(sorted(selected[key] - direct[key]))))
    return {'features.csv': summary, 'mapping.csv': mapping, 'evidence.csv': evidence, 'actions.csv': actions}
