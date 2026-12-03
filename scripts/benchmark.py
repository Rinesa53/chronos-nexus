#!/usr/bin/env python3
"""Run native C++ experiments, retain raw JSON, timings and dataset hashes."""
import argparse
import csv
import hashlib
import json
import os
import platform
import statistics
import subprocess
import time
from pathlib import Path
from generate_datasets import generate, SIZES

METHODS = {
    "dijkstra-greedy": ["--route","dijkstra","--strategy","greedy"],
    "constrained-greedy": ["--route","constrained","--strategy","greedy"],
    "adaptive-greedy": ["--route","adaptive","--strategy","greedy"],
    "adaptive-hybrid": ["--route","adaptive","--strategy","hybrid"],
    "adaptive-meta": ["--route","adaptive","--strategy","adaptive"],
    "hybrid-no-pruning": ["--route","adaptive","--strategy","hybrid","--no-pruning"],
}

def run(binary, dataset, result_file, flags, budget, memory, seed, category, size, method):
    command = [str(binary),"--input",str(dataset),"--output",str(result_file),
               "--time-ms",str(budget),"--memory-mb",str(memory),"--seed",str(seed),
               "--summary","--no-auto-supply"] + flags
    started = time.perf_counter()
    timed_out = False
    try:
        process = subprocess.run(command, capture_output=True, text=True, timeout=budget/1000+5)
        returncode, stderr = process.returncode, process.stderr[-2000:]
    except subprocess.TimeoutExpired:
        returncode, stderr, timed_out = -1, "Harness wall-clock guard exceeded", True
    wall = (time.perf_counter()-started)*1000
    data = {}
    if result_file.exists():
        try: data = json.loads(result_file.read_text())
        except (json.JSONDecodeError,UnicodeDecodeError): stderr += " Invalid or incomplete JSON"
    metrics = data.get("performance_statistics",{})
    score = data.get("civilization_score",{})
    return {"category":category,"size":size,"seed":seed,"method":method,
            "status":"harness_timeout" if timed_out else data.get("status","no_result"),
            "input_complete":data.get("input_complete",False),"horizon_reached":data.get("horizon_reached",False),
            "simulation_time":data.get("simulation_time"),"score":score.get("total"),
            "wall_ms":wall,"execution_ms":metrics.get("total_execution_time_ms"),
            "peak_memory_mb":metrics.get("peak_memory_consumption_bytes",0)/(1024*1024),
            "completed":metrics.get("completed_missions"),"failed":metrics.get("failed_missions"),
            "nodes":metrics.get("graph_nodes_explored"),"candidates":metrics.get("candidate_solutions_evaluated"),
            "pruning_percent":metrics.get("search_space_reduction_percentage"),
            "replanning_calls":metrics.get("replanning_calls"),
            "replanning_ms":metrics.get("total_replanning_time_ms"),
            "returncode":returncode,"stderr":stderr,"result":result_file.name,
            "budget_ms":budget,"memory_budget_mb":memory,"arguments":flags}

def repair_dataset(path, components=100):
    with path.open("w") as out:
        out.write('CHRONOS_NEXUS 1\nSIMULATION 4 1 0\nRESOURCE "food" 1 1\n')
        for i in range(components*4):
            id = i+1
            out.write(f'PLANET {id} "P{id}" 0 0 0 100 1 1 1\n')
            out.write(f'STOCK {id} "food" {100 if i%4==0 else 0} 0 0 200\n')
        for i in range(components):
            a,b,c,d = [4*i+j for j in (1,2,3,4)]
            for f,t,distance in [(a,b,1),(b,c,1),(b,d,2),(d,c,2)]:
                out.write(f'ROUTE {f} {t} {distance} 1 1 0 100 1 1 0 0 0\n')
            out.write(f'SHIP {i+1} "S{i}" {a} 20 20 20 1 1 0 0 1 "cargo"\n')
            out.write(f'MISSION {i+1} {a} {c} "food" 10 10 1 1 1 "cargo"\n')
        out.write('EVENT 1 0.5 "Local blockage" 1 ROUTE_AVAILABILITY 2 3 0\nEND\n')

def write_tables(rows, output):
    lines = ["# Measured native C++ experiments", "", "Times and scores are measurements from this machine; seeds are repeated observations, not optimum certificates.", "",
             "| Size | Method | Runs | Horizon reached | Mean score | Mean wall ms | Peak MiB |", "|---|---|---:|---:|---:|---:|---:|"]
    for size in SIZES:
        for method in METHODS:
            group = [r for r in rows if r['category']=='scalability' and r['size']==size and r['method']==method]
            if not group: continue
            values = [r['score'] for r in group if r['score'] is not None]
            mean = f"{statistics.mean(values):.3f}" if values else "n/a"
            lines.append(f"| {size} | {method} | {len(group)} | {sum(r['horizon_reached'] for r in group)}/{len(group)} | {mean} | {statistics.mean(r['wall_ms'] for r in group):.2f} | {max(r['peak_memory_mb'] for r in group):.2f} |")
    lines += ["", "Partial-horizon results include an explicit unfinished-horizon penalty. Missing scores mean that input/initial validation did not complete within the budget.", "",
              "## Incremental versus broad re-planning", "", "| Method | Seed | Re-plans | Re-planning ms | Completed |", "|---|---:|---:|---:|---:|"]
    for r in rows:
        if r['category']=='replanning':
            lines.append(f"| {r['method']} | {r['seed']} | {r['replanning_calls']} | {r['replanning_ms'] or 0:.6f} | {r['completed']} |")
    (output/'measurements.md').write_text('\n'.join(lines)+'\n')

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--binary',required=True,type=Path)
    parser.add_argument('--output',type=Path,default=Path('results/experiments'))
    parser.add_argument('--datasets',type=Path,default=Path('.benchmark-data'))
    parser.add_argument('--sizes',nargs='+',choices=SIZES,default=list(SIZES))
    parser.add_argument('--seeds',nargs='+',type=int,default=[1,2,3])
    parser.add_argument('--time-ms',type=float,default=10000)
    parser.add_argument('--memory-mb',type=int,default=1024)
    parser.add_argument('--extreme-repeats',type=int,default=1)
    args=parser.parse_args()
    args.binary=args.binary.resolve()
    args.output.mkdir(parents=True,exist_ok=True); args.datasets.mkdir(parents=True,exist_ok=True)
    environment={"platform":platform.platform(),"python":platform.python_version(),"processor":platform.processor(),
                 "cpu_count":os.cpu_count(),"binary_sha256":hashlib.sha256(args.binary.read_bytes()).hexdigest(),
                 "time_budget_ms":args.time_ms,"memory_budget_mb":args.memory_mb,
                 "note":"Extreme is a single-seed pilot by default; do not infer a confidence interval from n=1."}
    (args.output/'environment.json').write_text(json.dumps(environment,indent=2))
    rows=[]; manifests=[]
    def save():
        (args.output/'measurements.json').write_text(json.dumps(rows,indent=2))
        with (args.output/'measurements.csv').open('w',newline='') as out:
            if rows:
                writer=csv.DictWriter(out,fieldnames=list(rows[0])); writer.writeheader(); writer.writerows(rows)
        (args.output/'dataset-manifest.json').write_text(json.dumps(manifests,indent=2))
        write_tables(rows,args.output)
    for size in args.sizes:
        seeds=args.seeds[:args.extreme_repeats] if size=='extreme' else args.seeds
        for seed in seeds:
            dataset=args.datasets/f'{size}-{seed}.cnx'
            manifests.append(generate(dataset,size,seed))
            for method,flags in METHODS.items():
                # Ablation is run once per size; other methods use every requested seed.
                if method=='hybrid-no-pruning' and seed != seeds[0]: continue
                file=args.output/f'{size}-{seed}-{method}.json'
                row=run(args.binary,dataset,file,flags,args.time_ms,args.memory_mb,seed,'scalability',size,method)
                rows.append(row); save()
                print(json.dumps({k:row[k] for k in ('size','seed','method','status','horizon_reached','score','wall_ms')}),flush=True)
    dataset=args.datasets/'replanning.cnx'; repair_dataset(dataset)
    for seed in args.seeds:
        for method,extra in [('incremental',[]),('broad-replan',['--full-replan'])]:
            row=run(args.binary,dataset,args.output/f'replanning-{seed}-{method}.json',
                ['--route','constrained','--strategy','greedy']+extra,args.time_ms,args.memory_mb,seed,'replanning','400-locations',method)
            rows.append(row);save();print(json.dumps({k:row[k] for k in ('method','seed','replanning_calls','replanning_ms')}),flush=True)
    # Same seeded stochastic scenario: compare mean-time and upper-bound planning.
    demo=Path(__file__).resolve().parents[1]/'datasets/demo.cnx'
    for seed in args.seeds:
        for method,extra in [('stochastic-expected',[]),('stochastic-robust',['--robust'])]:
            row=run(args.binary,demo,args.output/f'{method}-{seed}.json',
                ['--route','adaptive','--strategy','hybrid','--stochastic']+extra,
                args.time_ms,args.memory_mb,seed,'uncertainty','demo',method)
            rows.append(row);save()
    print(f"Saved {len(rows)} measured runs to {args.output}")

if __name__=='__main__':main()
