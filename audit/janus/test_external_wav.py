"""Exercise the interchange and mismatch handling without an installed native build."""
import json
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch
import wave

import external_wav

FRAME = '4201020000000011'


def wav(path, channels=1, rate=48000, count=52800):
    with wave.open(str(path), 'wb') as stream:
        stream.setparams((channels, 2, rate, count, 'NONE', 'not compressed'))
        stream.writeframes(struct.pack('<h', -32768) * count * channels)


class ExternalWavTest(unittest.TestCase):
    def test_round_trip_and_mismatch(self):
        with tempfile.TemporaryDirectory(dir=external_wav.ROOT / 'out') as tmp:
            root = Path(tmp)
            path = root / 'peer.wav'
            wav(path)
            def native(args, check, env):
                raw = Path(env['JANUS_WAV_SAMPLES']).read_bytes()
                self.assertEqual(struct.unpack_from('=I', raw)[0], 52800)
                self.assertEqual(struct.unpack_from('=d', raw, 4)[0], -1)
                Path(env['JANUS_WAV_RESULT']).write_text('12.5 1.0 32\n' + FRAME + '\n')
            with patch.object(external_wav.subprocess, 'run', side_effect=native):
                report = external_wav.run(path, FRAME, root / 'match', 'release')
                self.assertTrue(report['match'])
                self.assertEqual(json.loads((root / 'match/report.json').read_text()), report)
                report = external_wav.run(path, '4201020000000010', root / 'wrong', 'release')
                self.assertFalse(report['match'])
                with self.assertRaises(FileExistsError):
                    external_wav.run(path, FRAME, root / 'match', 'release')

    def test_rejects_bad_inputs(self):
        with tempfile.TemporaryDirectory(dir=external_wav.ROOT / 'out') as tmp:
            root = Path(tmp)
            path = root / 'peer.wav'
            for params in ({'channels': 2}, {'rate': 44100}, {'count': 52799}):
                wav(path, **params)
                with self.assertRaises(ValueError):
                    external_wav.load_pcm(path)
            wav(path)
            for frame in ('', '32' + FRAME[2:], '4A01020000000011', FRAME + ' 00', 'aa'):
                with self.assertRaises(ValueError):
                    external_wav.run(path, frame, root / 'invalid', 'release')


if __name__ == '__main__':
    unittest.main()
