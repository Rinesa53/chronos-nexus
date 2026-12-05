#!/usr/bin/env python3
"""Adversarial nondominated fuel/time diamonds; actual native runs, no optimum claim."""
import argparse, hashlib, json
from pathlib import Path
from benchmark import run

def generate(path, layers):
    n=3*layers+1; final=1+3*layers; limit=2**(layers+2)
    with path.open('w') as out:
        out.write(f'CHRONOS_NEXUS 1\nSIMULATION 1 1 0\nRESOURCE "food" 1 1\n')
        for i in range(1,n+1):
            out.write(f'PLANET {i} "P{i}" 0 0 0 1 1 1 1\nSTOCK {i} "food" {10 if i==1 else 0} 0 0 20\n')
        for j in range(layers):
            a,b,c,d=1+3*j,2+3*j,3+3*j,4+3*j
            for f,t,time,fuel in [(a,b,1,2**j),(a,c,2**j,1),(b,d,1,1),(c,d,1,1)]:
                out.write(f'ROUTE {f} {t} 1 {time} {fuel} 0 100 1 1 0 0 0\n')
        out.write(f'SHIP 1 "S" 1 10 {limit} {limit} 1 1 0 0 1 "cargo"\n')
        out.write(f'MISSION 1 1 {final} "food" 1 {limit} 1 1 1 "cargo"\nEND\n')

def main():
    p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True)
    p.add_argument('--output',type=Path,default=Path('results/stress'));a=p.parse_args()
    a.output.mkdir(parents=True,exist_ok=True);rows=[]
    for layers in [12,18]:
        path=a.output/f'diamonds-{layers}.cnx';generate(path,layers)
        for method,flags in [('bounded',['--max-per-node','16']),('wide',['--max-per-node','4096']),
                             ('wide-no-dominance',['--max-per-node','4096','--no-pruning'])]:
            row=run(a.binary.resolve(),path,a.output/f'{layers}-{method}.json',
                ['--route','constrained','--strategy','greedy','--max-labels','500000','--max-states','500000']+flags,
                500,256,1,'adversarial',str(layers),method)
            row['dataset_sha256']=hashlib.sha256(path.read_bytes()).hexdigest();rows.append(row)
            print(json.dumps(row),flush=True)
    (a.output/'measurements.json').write_text(json.dumps(rows,indent=2))
    (a.output/'environment.json').write_text(json.dumps({'binary_sha256':hashlib.sha256(a.binary.read_bytes()).hexdigest(),
        'note':'Two diamond graphs deliberately grow nondominated tradeoffs. One run per configuration; horizon=1 is shorter than the flight, so use search work/status, not completed missions, for this stress test.'},indent=2))
if __name__=='__main__':main()
