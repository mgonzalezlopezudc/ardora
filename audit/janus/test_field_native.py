"""Check PCM sign extension, channel selection and excerpt limits."""
import tempfile
import unittest
import wave
from pathlib import Path

import numpy as np

from field_native import ROOT, read_segment


class FieldExcerpt(unittest.TestCase):
    def test_integer_pcm(self):
        with tempfile.TemporaryDirectory(dir=ROOT / 'out') as folder:
            path = Path(folder) / 'channels.wav'
            for width in (1, 2, 3, 4):
                with self.subTest(width=width):
                    half = 1 << (8 * width - 1)
                    values = [0, -half, -1, 0, half - 1, 0]
                    with wave.open(str(path), 'wb') as stream:
                        stream.setparams((2, width, 48000, len(values), 'NONE', 'not compressed'))
                        stream.writeframes(b''.join(
                            (x + (128 if width == 1 else 0)).to_bytes(width, 'little', signed=width != 1)
                            for v in values for x in (0, v)))
                    y, info = read_segment(path, 1 / 48000, 4 / 48000, 1, 48000)
                    np.testing.assert_array_equal(y, np.asarray(values[1:5]) / half)
                    self.assertEqual(info['start_frame'], 1)
                    left, _ = read_segment(path, 0, 6 / 48000, 0, 96000)
                    np.testing.assert_array_equal(left, np.zeros(12))
                    for channel, length in ((-1, 4), (2, 4), (1, 7)):
                        with self.assertRaises(ValueError):
                            read_segment(path, 0, length / 48000, channel, 48000)


if __name__ == '__main__':
    unittest.main()
