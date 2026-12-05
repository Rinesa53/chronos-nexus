#!/usr/bin/env python3
import argparse,json,statistics
from pathlib import Path
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--results',type=Path,default=Path('results/experiments'))
    args=parser.parse_args();rows=json.loads((args.results/'measurements.json').read_text())
    sizes=['small','medium','large','extreme']; methods=['dijkstra-greedy','constrained-greedy','adaptive-greedy','adaptive-hybrid','adaptive-meta']
    fig,axes=plt.subplots(1,3,figsize=(15,4.3))
    for method in methods:
        xs=[];times=[];memory=[];scores=[]
        for i,size in enumerate(sizes):
            selected=[r for r in rows if r['category']=='scalability' and r['size']==size and r['method']==method]
            if not selected:continue
            xs.append(i)
            times.append(statistics.mean(r['wall_ms'] for r in selected))
            peaks = [r["peak_memory_mb"] for r in selected if r["peak_memory_mb"]]
            memory.append(max(peaks) if peaks else float("nan"))
            completed = [r["score"] for r in selected if r["horizon_reached"] and r["score"] is not None]
            scores.append(statistics.mean(completed) if completed else float("nan"))
        axes[0].plot(xs,times,'o-',label=method);axes[1].plot(xs,memory,'o-',label=method);axes[2].plot(xs,scores,'o-',label=method)
    for ax,title,label in zip(axes,['Wall time','Peak process memory','Civilization score'],['milliseconds','MiB','score']):
        ax.set_xticks(range(4),sizes);ax.set_title(title);ax.set_ylabel(label);ax.grid(alpha=.25)
    axes[0].set_yscale('log');axes[1].set_yscale('log');axes[2].legend(fontsize=7)
    extreme_seeds = {row["seed"] for row in rows
                     if row["category"] == "scalability" and row["size"] == "extreme"}
    title = f"Native C++ scaling (Extreme seeds: {len(extreme_seeds)}; scores use completed horizons)"
    fig.suptitle(title, fontsize=10)
    fig.tight_layout();fig.savefig(args.results/'scalability.svg');fig.savefig(args.results/'scalability.png',dpi=180);plt.close(fig)
    selected=[r for r in rows if r['category']=='replanning']
    if selected:
        groups = {name: [row["replanning_ms"] for row in selected
                         if row["method"] == name and row["replanning_ms"] is not None]
                  for name in ("incremental", "broad-replan")}
        names = [name for name, values in groups.items() if values]
        if names:
            fig, ax = plt.subplots(figsize=(6, 4))
            ax.bar(names, [statistics.mean(groups[name]) for name in names])
            ax.set_ylabel("Mean total re-planning ms")
            ax.set_title("Local event: incremental vs broad repair")
            fig.tight_layout()
            fig.savefig(args.results / "replanning.svg")
            fig.savefig(args.results / "replanning.png", dpi=180)
            plt.close(fig)
if __name__=='__main__':main()
