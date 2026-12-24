import csv
import hashlib
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import numpy as np

from compare_gmsk_observations import EXPECTED_WAVEFORM, MODEL_MANIFEST, compare_observations
from generate_gmsk_reference import ONE_SLOT, TWO_SLOT, frame, prediction, scenario_interferer, waveform, wilson
from run_ais_catcher_reference import RAMP, SAMPLES_PER_BIT, observe_output, reference_channel_snr, sample_trial


REFERENCE = json.loads(MODEL_MANIFEST.read_text())
PROVENANCE = dict(
    EXPECTED_WAVEFORM, receiver='test', tool='test', tool_version='1', experiment='synthetic',
    trial_set='fixture', success_definition='exact', noise_measurement='calibrated',
    normalization='reference_channel', noise_reference_hz=25000, sample_rate_hz=None,
    source_artifact_sha256='0' * 64, seeds=[1])


def record(payload=ONE_SLOT, **overrides):
    row = dict(id='test', payload_hex=payload.hex(), encoded_bits=len(frame(payload)), ramp_bits=8,
               wanted_dbm=-115, noise_dbm=-117, trials=100, correct=50, frequency_offset_hz=0,
               channel_model='awgn', nominal_snr_db=9.0)
    row.update(overrides)
    return row


def interferer(payload=TWO_SLOT, **overrides):
    item = dict(payload_hex=payload.hex(), ramp_bits=8, offset_bits=0, ci_db=10)
    item.update(overrides)
    return item


class WaveformReferenceTests(unittest.TestCase):
    def test_modulation_index_and_gaussian_bandwidth(self):
        # M.1371-6 A2-2.3. Test the reference generator separately from
        # the packet radio, which reports no instantaneous phase.
        for rate in (16, 20):
            def increments(levels):
                burst = waveform(levels, 8, rate)
                self.assertEqual(len(burst), (8 + len(levels)) * rate)
                np.testing.assert_allclose(np.abs(burst), 1, atol=1e-12, rtol=0)
                data = burst[8 * rate:]
                return np.angle(data[1:] * data[:-1].conj())

            levels = np.zeros(20)
            baseline = increments(levels)
            levels[10] = 1
            pulse = increments(levels) - baseline
            # Reversing one symbol changes integrated phase by 2*pi*h.
            self.assertAlmostEqual(pulse.sum() / (2 * np.pi), 0.5, places=10)
            # Divide out the rectangular symbol to isolate the filter.
            # Its amplitude at 0.4 cycles per bit should be down by 3 dB.
            tone = np.exp(-2j * np.pi * 0.4 * np.arange(len(pulse)) / rate)
            gain = abs(pulse @ tone) / pulse.sum() / abs(tone[:rate].mean())
            self.assertAlmostEqual(gain, 2 ** -0.5, delta=0.0001)

    def test_complete_burst_phase(self):
        # Integrate the continuous Gaussian over each rectangular symbol
        # analytically. The generator instead convolves discrete samples.
        from scipy.special import ndtr

        sigma = np.sqrt(np.log(2)) / (2 * np.pi * 0.4)
        for payload in (ONE_SLOT, TWO_SLOT):
            levels = frame(payload)
            for rate in (16, 20):
                with self.subTest(bits=len(levels), rate=rate):
                    burst = waveform(levels, 8, rate)
                    data = burst[8 * rate:]
                    self.assertEqual(len(data), len(levels) * rate)
                    # Compare phase changes so the initial carrier phase cancels.
                    actual = np.angle(data[1:] * data[:-1].conj())
                    times = (np.arange(len(actual)) + 0.5) / rate
                    expected = np.zeros_like(times)
                    for i, level in enumerate(levels):
                        # Beyond six sigma the discarded area is below 2e-9.
                        window = slice(max(0, (i - 2) * rate), (i + 3) * rate)
                        t = times[window] - i
                        expected[window] += (2 * int(level) - 1) * (ndtr(t / sigma) - ndtr((t - 1) / sigma))
                    expected *= np.pi * 0.5 / rate
                    # Allow for midpoint sampling and the finite filter span.
                    np.testing.assert_allclose(actual, expected, rtol=0, atol=0.00015)
                    np.testing.assert_allclose(np.cumsum(actual - expected), 0, atol=0.002)


class CompareTests(unittest.TestCase):
    def setUp(self):
        context = TemporaryDirectory()
        self.addCleanup(context.cleanup)
        self.root = Path(context.name)
        self.source = self.root / 'input.json'
        self.next_output = 0

    def compare(self, *rows, expected=0, threshold=None, criterion='exact_wanted_payload', **metadata):
        self.source.write_text(json.dumps(dict(schema_version=1, success_criterion=criterion,
                                              provenance={**PROVENANCE, **metadata}, records=rows)))
        self.next_output += 1
        self.output = self.root / f'comparison-{self.next_output}'
        if expected is None:
            with self.assertRaises((ValueError, KeyError)):
                compare_observations(self.source, self.output, threshold)
            self.assertFalse(self.output.exists())
            return None
        self.assertEqual(compare_observations(self.source, self.output, threshold), expected)
        with (self.output / 'comparison.csv').open(newline='') as stream:
            results = list(csv.DictReader(stream))
        manifest = json.loads((self.output / 'manifest.json').read_text())
        self.assertEqual(manifest['source_sha256'], hashlib.sha256(self.source.read_bytes()).hexdigest())
        self.assertEqual(manifest['confidence_level'], 0.95)
        self.assertEqual(manifest['row_count'], len(results))
        return results

    def test_isolated_prediction_confidence_and_signed_difference(self):
        lo, hi = self.compare(record(id='lo', correct=100), record(id='hi', correct=0))
        expected = prediction(REFERENCE['tables'], ONE_SLOT, 8, -115, -117)
        for row, observed, count in ((lo, 0, 0), (hi, 1, 100)):
            self.assertEqual(row['prediction_domain'], 'in_grid')
            self.assertEqual(float(row['model_per']), expected)
            self.assertAlmostEqual(float(row['observed_minus_model_per']), observed - expected)
            self.assertEqual((float(row['wilson95_lower']), float(row['wilson95_upper'])), wilson(count, 100))
        files = {path.name: path.read_bytes() for path in self.output.iterdir()}
        self.compare(record(id='lo', correct=100), record(id='hi', correct=0))
        self.assertEqual(files, {path.name: path.read_bytes() for path in self.output.iterdir()})

    def test_incompatible_inputs_remain_measured_only(self):
        for criterion in ('training_lock', 'any_decoded_report', 'other'):
            row, = self.compare(record(), criterion=criterion)
            self.assertEqual(row['reason'], 'incompatible_success_criterion')
        row, = self.compare(record(), transmit_bt=0.5)
        self.assertEqual(row['reason'], 'incompatible_waveform')
        for stimulus in (record(frequency_offset_hz=1), record(channel_model='other')):
            row, = self.compare(stimulus)
            self.assertEqual(row['reason'], 'incompatible_channel')
            self.assertEqual(row['reference_interference_scenario'], '')
        row, = self.compare(record(wanted_dbm=None, noise_dbm=None),
                            normalization='unknown', noise_reference_hz=None)
        self.assertEqual(row['reason'], 'unavailable_reference_power')
        for offset in (0, 10000):
            row, = self.compare(record(interferer=interferer(ONE_SLOT, offset_bits=offset)))
            self.assertEqual(row['reason'], 'ambiguous_payload_attribution')
            self.assertEqual(row['model_per'], '')

    def test_bad_input_keeps_destination_absent(self):
        for row in (record(trials=True), record(correct=101), record(encoded_bits=1000),
                    record(wanted_dbm=4000), record(noise_dbm=-4000), record(payload_hex='0')):
            with self.subTest(row=row):
                self.compare(row, expected=None)
        self.compare(record(), record(), expected=None)
        self.compare(record(), expected=None, sample_rate_hz=-1)

    def test_outside_frame_domain_and_threshold(self):
        for payload in (b'\0', b'\xff' * 130, bytes.fromhex('201d6f34540000') + b'\xff' * 119):
            self.assertEqual(self.compare(record(payload), threshold=1, expected=1)[0]['reason'],
                             'unsupported_ais_frame_size')
        row, = self.compare(record(wanted_dbm=-137))
        self.assertEqual(row['reason'], 'isolated_outside_grid')
        row, = self.compare(record())
        threshold = abs(float(row['observed_minus_model_per']))
        self.compare(record(), threshold=threshold)
        self.compare(record(), threshold=threshold / 2, expected=1)

    def test_overlap_intervals_and_reference_match(self):
        case = next(case for case in REFERENCE['scenarios'] if case['name'] == 'full_overlap')
        other, ramp, offset, ci = scenario_interferer(case)
        stimulus = record(bytes.fromhex(case['payload']), ramp_bits=case['ramp'], wanted_dbm=case['wanted_dbm'],
                          noise_dbm=case['noise_dbm'], interferer=interferer(other, ramp_bits=ramp, offset_bits=offset, ci_db=ci))
        row, = self.compare(stimulus)
        self.assertEqual(row['reference_interference_scenario'], '1')
        self.assertEqual(row['prediction_domain'], 'in_grid')
        self.assertAlmostEqual(float(row['model_per']), case['model_per'])
        row, = self.compare({**stimulus, 'channel_model': 'other'})
        self.assertEqual(row['reference_interference_scenario'], '')
        row, = self.compare(record(interferer=interferer(offset_bits=40, ci_db=-10)))
        self.assertEqual(row['prediction_domain'], 'overlap_endpoint_possible')
        plain, = self.compare(record())
        for offset in (-10000, 10000):
            row, = self.compare(record(interferer=interferer(offset_bits=offset, ci_db=-4000)))
            self.assertEqual(row, plain)

    def test_independent_receiver_controls_and_noise_normalization(self):
        channel_a = b'!AIVDM,1,1,,A,13`d`r@01GPDVrFMhv:CeRvH0000,0*61'
        channel_b = channel_a.replace(b',A,', b',B,').replace(b'*61', b'*62')
        bits = ''.join(f'{octet:08b}' for octet in ONE_SLOT)
        self.assertEqual(observe_output(channel_b, bits)['correct'], 0)
        self.assertEqual(observe_output(channel_b)['false_vdm'], 1)
        all_lines = b'\n'.join((channel_a, channel_a, channel_b, channel_a[:-1] + b'0'))
        self.assertEqual(observe_output(all_lines, bits),
                         dict(correct=1, malformed_vdm=1, unexpected_vdm=1, duplicate_exact=1, false_vdm=0))
        self.assertEqual(reference_channel_snr(1, 192000 / 25000), 0)
        burst = waveform(frame(ONE_SLOT), RAMP, SAMPLES_PER_BIT)
        _, signal, noise = sample_trial(burst, np.random.default_rng(42), 2)
        self.assertAlmostEqual(reference_channel_snr(signal, noise), 2, delta=0.1)
