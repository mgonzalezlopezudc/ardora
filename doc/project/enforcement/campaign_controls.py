"""Perturb one campaign input at a time and require the specific rejection.

Use alongside a successful campaign replay of the unmodified fixtures.
The native runner needs the same build and environment for both runs.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
# Fixture, original text, replacement, expected diagnostic. A build or
# setup error is never evidence that a protocol comparison worked.
CONTROLS = (
    ('ais/M13716AisDailyManufacturerReport', 'manufacturerId = 1250999896491',
     'manufacturerId = 1250999896490', 'partB->getManufacturerId() == 1250999896491'),
    ('janus/JanusCarrierSenseBand', 'frequency=9415Hz,9465Hz',
     'frequency=9465Hz,9465Hz', 'energyBusy.front() == inside'),
    ('vdes/M20922VdesModeDimensions', '{32, 50000, 39,', '{32, 50000, 40,',
     'M.2092-2 packet-mode dimensions differ for Link ID 32'),
    ('dtn/BundleLifecycle', 'scheduleAt(SimTime(2), new cMessage("inject"))',
     'scheduleAt(SimTime(2100, SIMTIME_MS), new cMessage("inject"))', 'Incorrect initial dispatch state'),
    ('ais/M13716AisBinary8Fatdma', 'block.offset = 5032 - 4883;', 'block.offset = 5034 - 4883;',
     'bool(observation->priorities.count(slot)) == (scenario() != 0)'),
    ('dtn/BundleReassembly', 'beforeExpiry = holdSnapshots < 3', 'beforeExpiry = holdSnapshots < 2',
     'Wrong identity-specific reassembly holds at snapshot 2'),
    ('dtn/BundleReportDefaults', '0 1 1.2"', '0 1 1.200001"', 'Wrong set or size of reports at the return peer in case 2'),
    ('vdes/M20922VdeSatPeerIsolation', '>= 18 ? 250ns', '>= 18 ? 2us', 'Wrong number of ship fragment departures'),
)

# Run these in a separate directory because several fixtures also have
# an independent control in the original campaign.
PROFILE_CONTROLS = (
    ('ais/M13716AisBinary8MultiSlotRatdma', 'lastLegalBefore = 4952 - span', 'lastLegalBefore = 4953 - span',
     'candidates.count(lastLegalBefore)'),
    ('ais/M13716AisRatdmaAccess', 'double(rejected + 1) / count', 'double(rejected + 1) / (count + 1)',
     'cycle.getProbability() - double'),
    ('dtn/BundleReassembly', '4142434445', '41425a4445', 'Wrong byte-zero carrier payload in case 40'),
    ('dtn/BundleLifecycle', '!agent->hasPendingReception() || bytes <= 0',
     '!agent->hasPendingReception() || bytes <= 2', 'Missing pending reception before decoding'),
    ('vdes/M20922VdeSatPeerIsolation', '10 || ${case} == 21 || ${case} == 22 ? 1 : 0',
     '10 || ${case} == 22 ? 1 : 0', 'Unexpected allocation training observation'),
    ('dtn/BundleReportDefaults', '0 1 1.4"', '0 1 1.3"', 'Wrong set or size of reports at the return peer in case 5'),
)

# Independent limits and policy choices. Several controls use the same
# fixture, so retain their diagnostics in separate directories.
TRANSFER_CONTROLS = (
    ('dtn/BundleLocalClock', '*.agent.accurateClock = ${case} == 0',
     '*.agent.accurateClock = true', 'Wrong admission for clock subject 1'),
    ('dtn/BundleRegistrationPolicy', 'abandonOnFailureEids = "dtn://node/drop"',
     'abandonOnFailureEids = ""', 'Wrong passive retention after expiry'),
    ('dtn/BundleRegistrationPolicy', 'expect(0, 10, true);',
     'expect(0, 9);', 'Wrong service, order or payload for subject 9'),
    ('vdes/M20922VdeSatFragmentBoundaries', '{32, 1, 1}},',
     '{31, 1, 1}},', 'fragment 1 has Type 32, expected Type 31'),
    ('vdes/M20922VdeTerConcurrentSegmentIds', '${case} == 0 ? 0 : 16383',
     '${case} == 0 ? 0 : 16382', 'Unexpected VDE-TER transaction ID pair'),
    ('vdes/M20922VdeTerSegmentTypes', '| (segmentType << 6)',
     '| ((segmentType == 2 ? 0 : segmentType) << 6)', 'Vessel did not decode the intended VDE-TER segment discriminator'),
    ('vdes/M20922VdeTerConcurrentSegmentIds', '${case} == 0 ? 0 : 16383',
     '16384', 'Initial VDE-TER segment sequence must fit in 14 bits'),
    ('vdes/M20922VdeTerConcurrentSegmentIds', '${case} == 0 ? 0 : 16383',
     '-1', 'Initial VDE-TER segment sequence must fit in 14 bits'),
    ('dtn/BundleRegistrationPolicy', 'abandonOnFailureEids = "dtn://node/drop"',
     'abandonOnFailureEids = "dtn://node/drop dtn://node/drop"', 'Unknown or duplicate abandonment service EID'),
    ('dtn/BundleRegistrationPolicy', 'abandonOnFailureEids = "dtn://node/drop"',
     'abandonOnFailureEids = "dtn://node/other"', 'Unknown or duplicate abandonment service EID'),
)

FORWARDING_CONTROLS = (
    ('dtn/BundleAdapterChoice', '"receiver 9030 256 sensor 9010 256"',
     '"receiver 9030 68 sensor 9010 256"', 'Expected 1 application deliveries, got 0'),
    ('dtn/BundleAdapterChoice', 'report.reason != BundleStatusReason::NO_ADDITIONAL_INFORMATION',
     'report.reason != BundleStatusReason::NO_KNOWN_ROUTE', 'Wrong forwarding report on reserved contact'),
    ('dtn/BundleAdapterChoice', 'retireOnTcpNotAcceptable = ${case} == 3 || ${case} >= 5',
     'retireOnTcpNotAcceptable = ${case} >= 5', 'Unexpected post-contact forwarding state'),
    ('dtn/BundleDeterministicCbor', '{24, "5818"}',
     '{24, "590018"}', 'Plain payload length (24): CBOR differs at byte 51'),
    ('vdes/M20922VdeSatReallocationField', 'at(SimTime(114500, SIMTIME_MS), SUBMIT_OTHER);',
     'at(SimTime(123000, SIMTIME_MS), SUBMIT_OTHER);', 'Type 13 report 2 resource reallocation was 1, expected 0'),
)


WRITER_CONTROLS = (
    ('dtn/BundleTcpPartialWrite', '${case} == 14 ? 58B : 20B',
     '${case} == 14 ? 59B : 20B', 'Wrong number of locally submitted segment bytes'),
    ('dtn/BundleTcpPartialWrite', 'scenario == 3 ? 40 : 20);',
     'scenario == 3 ? 40 : 21);', 'Unexpected TCPCL stream at exchange 3 byte 0, got 0'),
    ('dtn/BundleTcpPartialWrite', '${case} == 3 ? 970ms : 0ms',
     '${case} == 3 ? 971ms : 0ms', 'Partial END did not terminate at the exact residence deadline'),
    ('dtn/BundleTcpPartialWrite', '${case} <= 8 ? 2 : 0',
     '${case} <= 8 ? 1 : 0', 'Unexpected TCPCL stream at exchange 2 byte 0, got 1'),
    ('dtn/BundleTcpPartialWrite', 'advertiseNodeId = ${case} != 9',
     'advertiseNodeId = true', 'Unexpected TCPCL stream at exchange 1 byte 20, got 12'),
    ('dtn/BundleTcpPartialWrite', '18446744073709551615',
     '18446744073709551616', 'initialTransferId must be an unsigned 64-bit decimal integer'),
    ('dtn/BundleTcpPartialWrite', 'add(fromHex("050005"), fromHex("050105"));',
     'add(fromHex("050000"), fromHex("050100"));', 'Unexpected TCPCL stream at exchange 3 byte 2, got 5'),
    ('dtn/BundleFragmentPrimary', '9f8a070100',
     '9f89070100', 'CRC-free fragment with BIB: expected disposition 4, got 1'),
    ('vdes/M20922MandatoryLinkIdEncoding', '"010001010010010000000110011"',
     '"110001010010010000000110011"', 'Training label mismatch for Link ID 4 at bit 0'),
    ('vdes/M20922MandatoryTurboTail', '{32, 0, 1248, {"0010"',
     '{32, 0, 1248, {"0110"', 'Turbo tail mismatch on Link 32 block 1 clock 1 at coded bit 1249'),
)


BASEBAND_AND_BP_CONTROLS = (
    ('vdes/M20922MandatoryBaseband', '0xd1ed0140',
     '0x51ed0140', 'Constellation mismatch on Link 4 symbol 27'),
    ('vdes/M20922MandatoryBaseband', '{5, 3, 7, 1}',
     '{5, 3, 7, 0}', 'Constellation mismatch on Link 1 symbol 0'),
    ('vdes/M20922MandatoryBaseband', 'asmPulse = referencePulse(0.35)',
     'asmPulse = referencePulse(0.34)', 'RRC sample mismatch on Link 1'),
    ('vdes/M20922MandatoryConstituents', '{4, 1, 4, 238,',
     '{4, 1, 4, 237,', 'Table 4 block length mismatch on Link 4'),
    ('dtn/BundleFragmentSecurityOrder', 'primary, bib, payloadField) != std::array{true, true}',
     'fragmentPrimary, bib, payloadField) != std::array{true, true}', 'The restored original bundle did not match both retained results'),
    ('dtn/BundleAdminPolicy', 'agentIndex == 0 || par("scenario").intValue() < 2',
     'agentIndex == 0 || par("scenario").intValue() < 3', 'Wrong administrative local/remote classification at BPA 1'),
)


BURST_AND_CANCELLATION_CONTROLS = (
    ('vdes/M20922MandatoryBaseband', '(-50 + 48.5 * j / steps)',
     '(-50 + 49.5 * j / steps)', 'Ramp power mismatch on Link 1 sample 1'),
    ('vdes/M20922MandatoryScrambledSpectrum', '2 * mask[offset] + mask[offset + 1]',
     'mask[offset] + 2 * mask[offset + 1]', 'Scrambled ASM label mismatch'),
    ('vdes/M20922MandatoryConstituents', '{34, 2, 16, 260,', '{34, 2, 16, 259,',
     'Table 4 block length mismatch on Link 34'),
    ('vdes/M20922MandatoryTurboTail', '{"0", {"xxxyz",', '{"0", {"xxyz",',
     'Tail 0 input 0 clock 1 mismatch at bit 2'),
    ('dtn/BundleCancellation', 'cancelAt(210, 0);\n            cancelAt(220',
     'cancelAt(210, 0, 0, "other");\n            cancelAt(220', 'result->getCanceled() == canceled'),
    ('dtn/BundleCancellation', 'report->getReasonCode() == 3',
     'report->getReasonCode() == 4', 'report->getReasonCode() == 4'),
)


def run(directory, controls=CONTROLS):
    directory.mkdir(parents=True, exist_ok=False)
    for name, old, new, diagnostic in controls:
        path = ROOT / 'tests/protocol' / (name + '.test')
        text = path.read_text()
        if text.count(old) != 1:
            raise ValueError(f'{path}: expected exactly one mutation site')
        with tempfile.TemporaryDirectory() as work:
            # Match the suite depth for relative test headers and fixture NED files.
            scratch = Path(work) / path.parent.name
            scratch.mkdir()
            for header in path.parent.parent.glob('*.h'):
                (scratch.parent / header.name).symlink_to(header)
            if (path.parent / 'fixture').is_dir():
                (scratch / 'fixture').symlink_to(path.parent / 'fixture', target_is_directory=True)
            for header in path.parent.glob('*.h'):
                (scratch / header.name).symlink_to(header)
            mutant = scratch / path.name
            mutant.write_text(text.replace(old, new))
            for mode in ('release', 'debug'):
                log = directory / f'{path.stem}-{mode}.log'
                with log.open('w') as stream:
                    result = subprocess.run(['tests/run-test', str(mutant)], cwd=ROOT, env=dict(os.environ, MODE=mode),
                                            stdout=stream, stderr=subprocess.STDOUT)
                if result.returncode != 1 or not any('Error:' in line and diagnostic in line
                                                      for line in log.read_text().splitlines()):
                    raise RuntimeError(f'{mode} {name}: expected rejection missing, see {log}')
                print(f'{mode} {name}: rejected as expected', flush=True)


def run_transfer_controls(directory, controls=TRANSFER_CONTROLS):
    for index, control in enumerate(controls):
        run(directory / str(index), [control])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='new directory for negative control logs')
    directory = parser.parse_args().directory
    run(directory)
    run(directory / 'profiles', PROFILE_CONTROLS)
    run_transfer_controls(directory / 'transfers')
    run_transfer_controls(directory / 'forwarding', FORWARDING_CONTROLS)
    run_transfer_controls(directory / 'writer', WRITER_CONTROLS)
    run_transfer_controls(directory / 'baseband-and-bp', BASEBAND_AND_BP_CONTROLS)
    run_transfer_controls(directory / 'burst-and-cancellation', BURST_AND_CANCELLATION_CONTROLS)
