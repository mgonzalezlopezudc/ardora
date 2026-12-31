"""Export a native Band A offer and a digest for an independent receiving modem."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import wave

import numpy as np

from external_wav import ROOT
from modem import crc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('frame', type=bytes.fromhex, help='version 4 baseline or 011-02 chat, including CRCs')
    parser.add_argument('output', type=Path, help='fresh output directory')
    args = parser.parse_args()
    frame = args.frame
    if not 8 <= len(frame) <= 488 or frame[0] >> 4 != 4 or crc(frame[:7], 0x107) != frame[7:8]:
        parser.error('Invalid version 4 baseline or frame size')
    if len(frame) > 8 and (len(frame) < 11 or crc(frame[8:-2], 0x18005) != frame[-2:]):
        parser.error('Invalid cargo CRC or size')
    root = args.output.resolve()
    root.mkdir(parents=True)
    raw = root / 'samples.bin'
    subprocess.run([ROOT / 'tests/run-test', Path(__file__).with_name('NativeOffer.test').resolve()],
                   check=True, env=dict(os.environ, MODE='release', JANUS_OFFER=frame.hex(), JANUS_RECORDING=str(raw)))
    samples = np.fromfile(raw, dtype='=f8')
    path = root / 'offer.wav'
    with wave.open(str(path), 'wb') as stream:
        stream.setparams((1, 2, 48000, 0, 'NONE', 'uncompressed'))
        stream.writeframes(np.rint(samples * 24000).astype('<i2').tobytes())
    report = dict(frame=frame.hex(), samples=len(samples), wav_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                  encoder_library_sha256=hashlib.sha256((ROOT / 'src/libARDORA.so').read_bytes()).hexdigest())
    (root / 'offer.json').write_text(json.dumps(report, indent=2) + '\n')
    print(path, report)


if __name__ == '__main__':
    main()
