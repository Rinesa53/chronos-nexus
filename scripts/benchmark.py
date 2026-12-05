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
import tempfile
import time
from contextlib import nullcontext
from pathlib import Path
from generate_datasets import generate, SIZES
from validate_result import load, validate

METHODS = {
    "dijkstra-greedy": ["--route","dijkstra","--strategy","greedy"],
    "constrained-greedy": ["--route","constrained","--strategy","greedy"],
    "adaptive-greedy": ["--route","adaptive","--strategy","greedy"],
    "adaptive-hybrid": ["--route","adaptive","--strategy","hybrid"],
    "adaptive-meta": ["--route","adaptive","--strategy","adaptive"],
    "hybrid-no-pruning": ["--route","adaptive","--strategy","hybrid","--no-pruning"],
}

def run(binary, dataset, result_file, flags, budget, memory, seed, category, size, method):
    data = {}
    raw_result = None
    with tempfile.TemporaryDirectory(dir=result_file.parent) as scratch:
        staged = Path(scratch) / "result.json"
        command = [str(binary), "--input", str(dataset), "--output", str(staged),
                   "--time-ms", str(budget), "--memory-mb", str(memory), "--seed", str(seed),
                   "--summary", "--no-auto-supply", *flags]
        started = time.perf_counter()
        timed_out = False
        try:
            process = subprocess.run(command, capture_output=True, text=True, errors="replace",
                                     timeout=budget / 1000 + 5)
            returncode, stderr = process.returncode, process.stderr[-2000:]
        except subprocess.TimeoutExpired:
            returncode, stderr, timed_out = -1, "Harness wall-clock guard exceeded", True
        wall = (time.perf_counter() - started) * 1000
        if returncode == 0 and staged.is_file():
            try:
                result = load(staged)
                validate(result)
            except (ValueError, KeyError, TypeError) as error:
                stderr += f" Invalid result: {error}"
            else:
                staged.replace(result_file)
                data, raw_result = result, result_file.name
    metrics = data.get("performance_statistics", {})
    score = data.get("civilization_score",{})
    return {"category":category,"size":size,"seed":seed,"method":method,
            "status":"harness_timeout" if timed_out else data.get("status","no_result"),
            "input_complete":data.get("input_complete",False),"horizon_reached":data.get("horizon_reached",False),
            "simulation_time":data.get("simulation_time"),"score":score.get("total"),
            "wall_ms":wall,"wall_budget_met":not timed_out and wall <= budget,
            "execution_ms":metrics.get("total_execution_time_ms"),
            "peak_memory_mb":metrics["peak_memory_consumption_bytes"] / (1024 * 1024)
            if "peak_memory_consumption_bytes" in metrics else None,
            "completed":metrics.get("completed_missions"),"failed":metrics.get("failed_missions"),
            "nodes":metrics.get("graph_nodes_explored"),"candidates":metrics.get("candidate_solutions_evaluated"),
            "states":metrics.get("states_explored"),"hybrid_passes":metrics.get("hybrid_passes_evaluated"),
            "pruning_percent":metrics.get("search_space_reduction_percentage"),
            "replanning_calls":metrics.get("replanning_calls"),
            "replanning_ms":metrics.get("total_replanning_time_ms"),
            "returncode":returncode,"stderr":stderr,"result":raw_result,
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

def hybrid_dataset(path):
    """Expose the utility gain from scheduling two smaller loads using the same stock."""
    with path.open("w", encoding="utf-8", newline="\n") as out:
        out.write('CHRONOS_NEXUS 1\nSIMULATION 2 1 0\nRESOURCE "food" 1 1\n'
                  'PLANET 1 "Origin" 0 0 0 1 1 1 1\nSTOCK 1 "food" 10 0 0 20\n'
                  'PLANET 2 "Target" 1 0 0 1 1 1 1\nSTOCK 2 "food" 0 0 0 20\n'
                  'ROUTE 1 2 1 1 1 0 10 1 1 0 0 0\n')
        for mission, amount in enumerate((10, 5, 5), 1):
            out.write(f'SHIP {mission} "S{mission}" 1 20 20 20 1 1 0 1 1 "cargo"\n')
            out.write(f'MISSION {mission} 1 2 "food" {amount} 2 1 1 1 "cargo"\n')
        out.write('END\n')


def write_tables(rows, output):
    lines = ["# Measured native C++ experiments", "", "Times and scores are measurements from this machine; seeds are repeated observations, not optimum certificates.", "",
             "| Size | Method | Runs | Horizon reached | Within wall budget | Mean score | Mean wall ms | Peak MiB |",
             "|---|---|---:|---:|---:|---:|---:|---:|"]
    for size in SIZES:
        for method in METHODS:
            group = [r for r in rows if r['category']=='scalability' and r['size']==size and r['method']==method]
            if not group: continue
            values = [r['score'] for r in group if r['score'] is not None]
            mean = f"{statistics.mean(values):.3f}" if values else "n/a"
            peaks = [r["peak_memory_mb"] for r in group if r["peak_memory_mb"] is not None]
            peak = f"{max(peaks):.2f}" if peaks else "n/a"
            lines.append(f"| {size} | {method} | {len(group)} | {sum(r['horizon_reached'] for r in group)}/{len(group)}"
                         f" | {sum(r['wall_budget_met'] for r in group)}/{len(group)} | {mean}"
                         f" | {statistics.mean(r['wall_ms'] for r in group):.2f} | {peak} |")
    lines += ["", "Partial-horizon results include an explicit unfinished-horizon penalty. Missing scores mean that input/initial validation did not complete within the budget.", "",
              "## Incremental versus broad re-planning", "", "| Method | Seed | Re-plans | Re-planning ms | Completed |", "|---|---:|---:|---:|---:|"]
    for r in rows:
        if r['category']=='replanning':
            lines.append(f"| {r['method']} | {r['seed']} | {r['replanning_calls']} | {r['replanning_ms'] or 0:.6f} | {r['completed']} |")
    lines += ["", "## Hybrid pass limits on the same cargo fixture", "",
              "| Method | Evaluated passes | Completed | Score | Wall ms | Peak MiB | States |",
              "|---|---:|---:|---:|---:|---:|---:|"]
    for row in rows:
        if row["category"] == "hybrid":
            lines.append(f"| {row['method']} | {row['hybrid_passes']} | {row['completed']}"
                         f" | {row['score']} | {row['wall_ms']:.2f} | {row['peak_memory_mb']} | {row['states']} |")
    (output/'measurements.md').write_text('\n'.join(lines)+'\n', encoding="utf-8")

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
    parser.add_argument('--transient-datasets', action='store_true',
                        help='Keep the hash manifest and release each generated scaling input after its runs')
    parser.add_argument('--resume', action='store_true',
                        help='Continue an interrupted experiment with the same binary, seeds and budgets')
    args=parser.parse_args()
    if not 1 <= args.extreme_repeats <= len(args.seeds):
        parser.error("--extreme-repeats must be between 1 and the number of seeds")
    args.binary=args.binary.resolve()
    args.output.mkdir(parents=True,exist_ok=True); args.datasets.mkdir(parents=True,exist_ok=True)
    environment={"platform":platform.platform(),"python":platform.python_version(),"processor":platform.processor(),
                 "cpu_count":os.cpu_count(),"binary_sha256":hashlib.sha256(args.binary.read_bytes()).hexdigest(),
                 "time_budget_ms":args.time_ms,"memory_budget_mb":args.memory_mb,
                 "sizes": args.sizes, "seeds": args.seeds,
                 "extreme_seeds": args.seeds[:args.extreme_repeats] if "extreme" in args.sizes else [],
                 "wall_guard_grace_ms": 5000,
                 "note":"Wall time includes start-up and output flush; wall_budget_met uses the requested budget without grace."}
    environment_file = args.output / "environment.json"
    rows = []
    manifests = []
    if args.resume:
        prior_environment = json.loads(environment_file.read_text(encoding="utf-8"))
        for key in ("binary_sha256", "time_budget_ms", "memory_budget_mb", "extreme_seeds", "sizes", "seeds"):
            if prior_environment.get(key, environment[key]) != environment[key]:
                parser.error(f"--resume requires the original {key}")
        rows = json.loads((args.output / "measurements.json").read_text(encoding="utf-8"))
        manifests = json.loads((args.output / "dataset-manifest.json").read_text(encoding="utf-8"))
        environment["resumed"] = True
    environment_file.write_text(json.dumps(environment, indent=2), encoding="utf-8")
    measured = {(row["category"], row["size"], row["seed"], row["method"]) for row in rows}

    def record_manifest(item):
        for old in manifests:
            if (old["size"], old.get("seed")) == (item["size"], item.get("seed")):
                if old["sha256"] != item["sha256"]:
                    raise ValueError(f"Dataset hash changed for {item['size']} seed {item.get('seed')}")
                old.update(item)
                return
        manifests.append(item)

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
            pending = [(method, flags) for method, flags in METHODS.items()
                       if (method != "hybrid-no-pruning" or seed == seeds[0])
                       and ("scalability", size, seed, method) not in measured]
            if not pending:
                continue
            storage = (tempfile.TemporaryDirectory(dir=args.datasets) if args.transient_datasets
                       else nullcontext(args.datasets))
            with storage as directory:
                dataset = Path(directory) / f"{size}-{seed}.cnx"
                manifest = generate(dataset, size, seed)
                if args.transient_datasets:
                    manifest["path"] = dataset.name
                    manifest["retained"] = False
                record_manifest(manifest)
                for method, flags in pending:
                    file = args.output / f"{size}-{seed}-{method}.json"
                    row = run(args.binary, dataset, file, flags, args.time_ms, args.memory_mb,
                              seed, "scalability", size, method)
                    rows.append(row)
                    save()
                    print(json.dumps({k: row[k] for k in ("size", "seed", "method", "status",
                                                           "horizon_reached", "score", "wall_ms")}), flush=True)
    dataset=args.datasets/'replanning.cnx'; repair_dataset(dataset)
    record_manifest({"path": str(dataset), "size": "400-locations",
                     "sha256": hashlib.sha256(dataset.read_bytes()).hexdigest()})
    for seed in args.seeds:
        for method,extra in [('incremental',[]),('broad-replan',['--full-replan'])]:
            if ("replanning", "400-locations", seed, method) in measured:
                continue
            row=run(args.binary,dataset,args.output/f'replanning-{seed}-{method}.json',
                ['--route','constrained','--strategy','greedy']+extra,args.time_ms,args.memory_mb,seed,'replanning','400-locations',method)
            rows.append(row);save();print(json.dumps({k:row[k] for k in ('method','seed','replanning_calls','replanning_ms')}),flush=True)
    # Same seeded stochastic scenario: compare mean-time and upper-bound planning.
    demo=Path(__file__).resolve().parents[1]/'datasets/demo.cnx'
    record_manifest({"path": "datasets/demo.cnx", "size": "demo",
                     "sha256": hashlib.sha256(demo.read_bytes()).hexdigest()})
    for seed in args.seeds:
        for method,extra in [('stochastic-expected',[]),('stochastic-robust',['--robust'])]:
            if ("uncertainty", "demo", seed, method) in measured:
                continue
            row=run(args.binary,demo,args.output/f'{method}-{seed}.json',
                ['--route','adaptive','--strategy','hybrid','--stochastic']+extra,
                args.time_ms,args.memory_mb,seed,'uncertainty','demo',method)
            rows.append(row);save()
    fixture = args.datasets / "hybrid-cargo.cnx"
    hybrid_dataset(fixture)
    record_manifest({"path": str(fixture), "size": "cargo-fixture",
                     "sha256": hashlib.sha256(fixture.read_bytes()).hexdigest()})
    for passes in (1, 2, 3):
        method = f"hybrid-{passes}-pass"
        if ("hybrid", "cargo-fixture", args.seeds[0], method) in measured:
            continue
        row = run(args.binary, fixture, args.output / f"{method}.json",
                  ["--route", "adaptive", "--strategy", "hybrid", "--hybrid-passes", str(passes)],
                  args.time_ms, args.memory_mb, args.seeds[0], "hybrid", "cargo-fixture", method)
        rows.append(row)
        save()
        print(json.dumps(row), flush=True)
    save()
    print(f"Saved {len(rows)} measured runs to {args.output}")

if __name__=='__main__':main()
