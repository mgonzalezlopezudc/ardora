# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run measured and synthetic-control multipath/PER scenarios and verify their mean SNIR."""
import argparse
import cmath
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]

sys.path.insert(0, str(ROOT / "tests"))
from ardora_jobs import add_jobs

HERE = Path(__file__).resolve().parent

def require(ok, message):
    if not ok: raise ValueError(message)

def frames(path):
    result = []
    for line in path.read_text().splitlines():
        x = line.split(); n, count = map(int, x[:2]); p = list(map(float, x[2:2+2*n+1])); vals = list(map(float, x[2+2*n+1:]));
        require(len(p) == 2*n+1 and len(vals) == 2*count, 'bad input frame')
        result.append((n, p, list(zip(vals[::2], vals[1::2]))))
    require(len(result) == 100, 'expected 100 input frames')
    return result

def retention(n, p, compensated):
    slope = (p[n]-p[0])/n if compensated else 0
    return abs(sum(cmath.exp(1j*(p[n+i]-slope*i)) for i in range(n))/n)**2

def predicted(frame, frequency, compensated):
    n,p,taps = frame
    f = frequency/1000; f2=f*f
    a=.11*f2/(1+f2)+44*f2/(4100+f2)+.000275*f2+.003
    gain=10**(-(15*math.log10(150)+a*149/1000)/10)
    ratio=2.5e-6*gain/10**((-68-30)/10)
    # The simulation quantizes each tap delay to nanoseconds.
    spread=round(taps[-1][0]*1e9)/1e9
    return ratio*retention(n,p,compensated)*sum(power for _,power in taps)*.01/(.01+spread)

def vector(path, module, name):
    ids = set(); values=[]
    for line in path.read_text().splitlines():
        x=line.split()
        if len(x)>=5 and x[0]=='vector' and x[2] == module and x[3] == name: ids.add(x[1])
        elif len(x)==4 and x[0] in ids: values.append(float(x[3]))
    return values

def vector_times(path, module, name):
    ids=set(); times=[]
    for line in path.read_text().splitlines():
        x=line.split()
        if len(x)>=5 and x[0]=='vector' and x[2]==module and x[3]==name: ids.add(x[1])
        elif len(x)==4 and x[0] in ids: times.append(round(float(x[2])*1e9))
    return times

def scalar(path, name):
    for line in path.read_text().splitlines():
        x=shlex.split(line)
        if len(x)==4 and x[:2]==['scalar','MeasuredReplay.receiver.receiver'] and x[2]==name:
            return float(x[3])
    raise ValueError('missing scalar '+name)

def per_at(snir, table):
    db = 10*math.log10(snir)
    if db < table[0][0]: return table[0][1], True
    if db > table[-1][0]: return table[-1][1], True
    for (x,p), (y,q) in zip(table, table[1:]):
        if db <= y: return p+(q-p)*(db-x)/(y-x), False
    raise ValueError('invalid table')

def control(source, output, sudden):
    with output.open('w') as f:
        for n, p, taps in frames(source):
            # A half-cycle over the current 10 ms; known tracking and surprise cases.
            phase=[math.pi * (max(0, i-n) if sudden else i)/n for i in range(2*n+1)]
            vals=[str(n),str(len(taps))]+[format(x,'.17g') for x in phase]
            for delay,power in taps: vals += [format(delay,'.17g'),format(power,'.17g')]
            f.write(' '.join(vals)+'\n')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--mode', choices=('release', 'debug'), required=True)
    p.add_argument('--output', type=Path, required=True)
    add_jobs(p)
    a = p.parse_args()
    out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
    for name,digest in {'red_2.trace':'e99b4f015fffa22f2d230d6904d7d55d4c6813378877e40e19cc649ca9ad9979', 'blue_1.trace':'c5df48ac594bca41465ab7e902c02fc0f3bafa9fd677a331a67c7441cd79ddad'}.items():
        require(hashlib.sha256((HERE/name).read_bytes()).hexdigest()==digest, 'measured excerpt digest mismatch')
    with (out/'fit.json').open('w') as log:
        subprocess.run([sys.executable,str(ROOT/'showcases/acousticmodems/calibration/waveform_fit.py'),str(out/'fit')],cwd=ROOT,check=True,stdout=log)
    constant=out/'constant.trace'; sudden=out/'sudden.trace'
    control(HERE/'red_2.trace',constant,False); control(HERE/'red_2.trace',sudden,True)
    cases=[('Red','red_2.trace',25000,False),('RedCompensated','red_2.trace',25000,True),('Blue','blue_1.trace',13000,False),('BlueCompensated','blue_1.trace',13000,True),('Constant','constant.trace',25000,False),('ConstantCompensated','constant.trace',25000,True),('SuddenCompensated','sudden.trace',25000,True)]
    with (out/'fit/waveform-per.csv').open() as f:
        table=[(float(row['snir_db']),float(row['per'])) for row in csv.DictReader(f)]

    def check_case(case):
        name, file, frequency, compensated = case
        d=out/name; d.mkdir(exist_ok=True)
        (d/'waveform-per.csv').write_text((out/'fit/waveform-per.csv').read_text())
        (d/'waveform-profile.txt').write_text((out/'fit/waveform-profile.txt').read_text().replace('centerFrequencyHz=11520',f'centerFrequencyHz={frequency}'))
        trace = (out if name.startswith(('Constant','Sudden')) else HERE)/file
        config=('Blue' if frequency==13000 else 'Red')+('Compensated' if compensated else '')
        sca=d/'run.sca'; vec=d/'run.vec'
        cmd=[str(ROOT/'bin/ardora'),'--'+a.mode,'-u','Cmdenv','-f',str(HERE/'omnetpp.ini'),'-c',config,f'--result-dir={d}',f'--output-scalar-file={sca}',f'--output-vector-file={vec}',f'--*.radioMedium.propagation.replayFile="{trace}"']
        run=subprocess.run(cmd,cwd=ROOT,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT); (d/'run.log').write_text(run.stdout)
        require(run.returncode==0, f'{name} simulator failed; see {d}/run.log')
        observed=vector(vec,'MeasuredReplay.measurement','meanSnir:vector')
        source_frames=frames(trace)
        expected=[predicted(frame,frequency,compensated) for frame in source_frames]
        expected_end=[1_110_000_000 + i*100_000_000 + round(frame[2][-1][0]*1e9) for i,frame in enumerate(source_frames)]
        require(vector_times(vec,'MeasuredReplay.measurement','meanSnir:vector')==expected_end, name+' arrival timeline mismatch')
        require(len(observed)==100 and scalar(sca,'PER attempts')==100, name+' missing reception')
        require(all(math.isclose(x,y,rel_tol=3e-6) for x,y in zip(observed,expected)),name+' mean SNIR disagrees with time-integrated oracle')
        probabilities = [per_at(value, table) for value in observed]
        recorded = vector(vec, 'MeasuredReplay.receiver', 'packetErrorRate:vector')
        require(len(recorded)==100 and all(math.isclose(x,p[0],abs_tol=1e-10) for x,p in zip(recorded,probabilities)), name+' PER interpolation mismatch')
        outside=sum(int(p[1]) for p in probabilities)
        require(scalar(sca, 'PER outside table range')==outside, name+' out-of-range count mismatch')
        require(name.startswith(('Constant','Sudden')) or outside==0, name+' exceeded calibrated table')
        failures=scalar(sca,'PER failures')
        decoded=vector(vec,'MeasuredReplay.measurement','decoded:vector')
        require(len(decoded)==100 and sum(1-x for x in decoded)==failures, name+' decode count mismatch')
        mean=sum(p[0] for p in probabilities)
        variance=sum(p[0]*(1-p[0]) for p in probabilities)
        require(abs(failures-mean) <= 6*math.sqrt(variance)+1, name+' failure count outside six-sigma bound')
        return dict(config=name, attempts=100, failures=int(failures), outside_table=outside,
                    mean_snir=observed, expected_mean_snir=expected)

    # Keep the report and the negative control in case order, regardless of completion order.
    if a.jobs == 1:
        results = [check_case(case) for case in cases]
    else:
        with ThreadPoolExecutor(max_workers=a.jobs) as pool:
            results = list(pool.map(check_case, cases))

    # Reject a changed observation and demonstrate that compensation tracks a known
    # constant offset but cannot foresee an abrupt offset change.
    def matched(x,y): return len(x)==len(y) and all(math.isclose(a,b,rel_tol=3e-6) for a,b in zip(x,y))
    altered=results[0]['mean_snir'].copy(); altered[0]*=1.1
    require(not matched(altered,results[0]['expected_mean_snir']),'negative observation control passed unexpectedly')
    by={r['config']:r for r in results}
    for uncomp, comp, abrupt in zip(by['Constant']['mean_snir'],by['ConstantCompensated']['mean_snir'],by['SuddenCompensated']['mean_snir']):
        require(comp > 2.4*uncomp and math.isclose(abrupt,uncomp,rel_tol=3e-6),'phase tracker control failed')
    (out/'results.json').write_text(json.dumps({'mode':a.mode,'cases':results,'controls':'passed'},indent=2)+'\n')
    print(f'{a.mode}: {len(results)} scenarios, 700 verified receptions; controls passed')

if __name__ == '__main__': main()
