"""Generate paired one-hop simulations and reduce one row per condition."""
import csv
from pathlib import Path
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
COUNT = 32


def cases(mode):
    # Background increase (dB), jammer power (uW), start (chips),
    # tone (-1 for a JANUS frame), number of emissions, cargo variant.
    for noise in (0, 15, 17, 18, 19, 20, 21, 22, 24, 25, 30, 38, 39, 40):
        yield noise, 0, 0, -1, 0, 0
    for power in (0.1, 1, 10):
        for delay in (-1, 0, 0.5, 1, 1.5, 2, 2.5, 3, 4, 8, 16, 32, 80):
            yield 0, power, delay, -1, 1, 0
    for power in (0.1, 10):
        for tone in range(3):
            for delay, pulses in [(0, 1), (12, 1), (0, 8), (40, 8)]:
                yield 0, power, delay, tone, pulses, 0
    if mode != 'per':
        for cargo in (1, 2):
            yield 0, 0, 0, -1, 0, cargo
        yield 0, 10, 176, 1, 20, 1


def run(mode, work, seed):
    rows = list(cases(mode))
    network = (HERE / 'Study.ned').read_text()
    profile = ROOT / 'showcases/acousticsensitivity/contrast'
    if mode == 'per':
        network = network.replace(': AcousticRadioMedium;', ': AcousticPerMedium;').replace(': JanusRadio;', ': JanusPerRadio;')
        extra = f'''**.profileId = "synthetic-janus-contrast"
**.metadataFile = "{profile}.txt"
**.tableFile = "{profile}.csv"'''
    elif mode == 'chip':
        extra = '''*.sink.receiver.typename = "ObservedReceiver"
*.sink.receiver.chipDecoding = true'''
    else:
        extra = ''
    (work / 'Study.ned').write_text(network)
    ini = f'''[General]
network = Trial
simtime-resolution = ns
sim-time-limit = {3*COUNT}s
seed-set = {seed}
num-rngs = 2
*.sink.receiver.rng-0 = 1
**.scalar-recording = false
**.vector-recording = false
*.probe.count = {COUNT}
*.probe.row = ${{row=0..{len(rows)-1}}}
*.radioMedium.mediumLimitCache.maxTransmissionDuration = 3s
*.position.initialX = 150m
**.initialX = 0m
**.initialY = 0m
**.initialZ = 0m
**.initFromDisplayString = false
**.subjectModule = ""
*.sink.antenna.mobilityModule = "^.^.origin"
**.antenna.mobilityModule = "^.^.position"
*.source.initialRadioMode = "transmitter"
*.other.initialRadioMode = "transmitter"
**.receiver.energyDetection = -45dBm
**.receiver.analogModel.defaultSensitivity = -90dBm
{extra}
'''
    for index, (key, unit) in enumerate([('radioMedium.backgroundNoise.powerSpectralDensity', 'dBmWpMHz'),
            ('other.transmitter.analogModel.power', 'uW'), ('probe.offset', ''),
            ('probe.tone', ''), ('probe.pulses', ''), ('probe.cargo', '')]):
        values = [r[index] for r in rows]
        if index == 0:
            values = [v - 66.19093330626742 for v in values]
        if index == 1:
            values = [v or 1 for v in values]
        if index == 2:
            values = [int(v * 6250000) for v in values]
        ini += '*.' + key + ' = ${v' + str(index) + '=' + ','.join(map(str, values)) + ' ! row}' + unit + '\n'
    (work / 'omnetpp.ini').write_text(ini + '**.transmitter.analogModel.power = 1uW\n')
    raw = work / 'study.csv'
    raw.unlink(missing_ok=True)
    subprocess.run([ROOT / 'bin/ardora', '--release', '-u', 'Cmdenv', '-n', '.', '-l', work / 'probe',
                    '-f', 'omnetpp.ini', '-r', f'0..{len(rows)-1}', '--cmdenv-express-mode=true'],
                   cwd=work, check=True)
    for i, (case, line) in enumerate(zip(rows, raw.read_text().splitlines(), strict=True)):
        index, tx, attempts, acquired, phy, valid, latency, cpu = map(float, line.split(','))
        assert index == i and tx == COUNT and 0 <= valid <= phy <= attempts <= tx
        if mode == 'chip':
            assert phy <= acquired <= attempts
        if i == 0 or case[-1] == 1 and not case[4]:
            assert valid == tx
        if case[-1] == 2:
            assert phy == tx and valid == 0
        assert abs(latency - valid * (1.7 if case[-1] else 1.2)) < 1e-6
        yield [mode, seed, *case, COUNT, int(attempts), int(acquired) if mode == 'chip' else '',
               int(phy), int(valid), round(valid * (96 if case[-1] else 64) / (3*tx), 4),
               round(latency/valid, 3) if valid else '', round(cpu * 1e6 / tx, 2)]


if __name__ == '__main__':
    directory = Path(sys.argv[1]).resolve()
    if not __debug__:
        sys.exit('Run with assertions enabled')
    results = [r for mode in ('threshold', 'chip', 'per')
               for seed in ((42, 43, 44, 45) if mode == 'per' else (42,))
               for r in run(mode, directory, seed)]
    with (directory / 'results.csv').open('w') as stream:
        writer = csv.writer(stream, lineterminator='\n')
        writer.writerow('mode seed noise_delta_db jammer_uW offset_chips tone pulses cargo offers attempts intact_preamble phy_ok exact_frames frame_bps latency_s cpu_us_per_offer'.split())
        writer.writerows(results)
