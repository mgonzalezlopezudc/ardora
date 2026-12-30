"""Inject a matched late interleaver fault in isolated native fixture copies."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
source = (ROOT / 'src/ardora/physicallayer/wireless/janus/JanusCargo.cc').read_text()
codec = source[source.index('namespace {'):source.index('std::vector<uint8_t> correctJanusFrame')]
# Exchange neighboring interleaved bits 32..63 in cargo in both directions.
# This preserves the prefix and round trip while violating the wire mapping.
assert codec.count('(i * stride)') == 2
codec = codec.replace('(i * stride)', '((begin && i >= 32 && i < 64 ? i ^ 1 : i) * stride)', 1)
codec = codec.replace('(i * stride)', '((begin == baselineChips && i >= 32 && i < 64 ? i ^ 1 : i) * stride)')
helper = '''
#include "ardora/physicallayer/wireless/janus/JanusPhyProfile.h"
namespace fault {
using namespace inet;
using namespace inet::janus;
''' + codec + '}\n'


def mutate(path, output):
    fixture = path.read_text().replace('encodeJanusTones(', 'fault::encodeJanusTones(')
    fixture = fixture.replace('recoverJanusFrame(', 'fault::recoverJanusFrame(')
    output.write_text(fixture.replace('%activity:', helper + '\n%activity:'))


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as work:
        old = Path(work) / 'Prefix.test'
        new = Path(work) / 'Exchange.test'
        mutate(ROOT / 'tests/unit/JanusChatCoding_1.test', old)
        mutate(HERE / 'Codec.test', new)
        subprocess.run([ROOT / 'tests/run-test', old], env=dict(os.environ, MODE='release'), check=True)
        result = subprocess.run([sys.executable, HERE / 'interop.py', sys.argv[1], new],
                                capture_output=True, text=True)
        if not result.returncode or 'Reference framing mismatch for 460b' not in result.stdout + result.stderr:
            sys.exit(result.stdout + result.stderr)
        frozen = Path(work) / 'Frozen.test'
        mutate(ROOT / 'tests/unit/JanusExternalCodec_1.test', frozen)
        frozen.write_text(frozen.read_text().replace('#include "JanusExternalVectors.h"',
                          f'#include "{ROOT}/tests/unit/JanusExternalVectors.h"').replace(
                          '#include "../protocol/janus/JanusCheck.h"',
                          f'#include "{ROOT}/tests/protocol/janus/JanusCheck.h"'))
        result = subprocess.run([ROOT / 'tests/run-test', frozen], env=dict(os.environ, MODE='release'),
                                capture_output=True, text=True)
        if not result.returncode or 'fault::encodeJanusTones(bytes) == bins' not in result.stdout + result.stderr:
            sys.exit(result.stdout + result.stderr)
        print('Paired cargo permutation survived the prefix test and failed both full-vector tests.')
