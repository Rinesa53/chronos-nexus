# Measured native C++ experiments

Times and scores are measurements from this machine; seeds are repeated observations, not optimum certificates.

| Size | Method | Runs | Horizon reached | Mean score | Mean wall ms | Peak MiB |
|---|---|---:|---:|---:|---:|---:|
| small | dijkstra-greedy | 3 | 3/3 | 71.505 | 5.36 | 13.75 |
| small | constrained-greedy | 3 | 3/3 | 70.879 | 4.92 | 13.75 |
| small | adaptive-greedy | 3 | 3/3 | 70.878 | 6.10 | 13.75 |
| small | adaptive-hybrid | 3 | 3/3 | 70.126 | 6.41 | 13.75 |
| small | adaptive-meta | 3 | 3/3 | 71.080 | 5.32 | 13.75 |
| small | hybrid-no-pruning | 1 | 1/1 | 69.942 | 6.35 | 13.75 |
| medium | dijkstra-greedy | 3 | 3/3 | 68.501 | 43.51 | 14.19 |
| medium | constrained-greedy | 3 | 3/3 | 67.656 | 43.50 | 14.19 |
| medium | adaptive-greedy | 3 | 3/3 | 67.657 | 39.39 | 14.19 |
| medium | adaptive-hybrid | 3 | 3/3 | 66.549 | 60.66 | 14.19 |
| medium | adaptive-meta | 3 | 3/3 | 67.656 | 43.69 | 14.19 |
| medium | hybrid-no-pruning | 1 | 1/1 | 66.495 | 116.17 | 14.19 |
| large | dijkstra-greedy | 3 | 3/3 | 59.144 | 504.59 | 42.70 |
| large | constrained-greedy | 3 | 3/3 | 58.556 | 495.80 | 42.35 |
| large | adaptive-greedy | 3 | 3/3 | 58.548 | 524.91 | 42.54 |
| large | adaptive-hybrid | 3 | 3/3 | 56.917 | 780.90 | 41.84 |
| large | adaptive-meta | 3 | 3/3 | 58.580 | 395.83 | 42.52 |
| large | hybrid-no-pruning | 1 | 1/1 | 58.206 | 1851.72 | 44.98 |
| extreme | dijkstra-greedy | 1 | 1/1 | 56.484 | 7950.64 | 411.59 |
| extreme | constrained-greedy | 1 | 1/1 | 56.566 | 5234.66 | 408.38 |
| extreme | adaptive-greedy | 1 | 1/1 | 56.635 | 4960.17 | 410.33 |
| extreme | adaptive-hybrid | 1 | 1/1 | 54.012 | 8806.59 | 398.93 |
| extreme | adaptive-meta | 1 | 1/1 | 56.679 | 4753.31 | 410.36 |
| extreme | hybrid-no-pruning | 1 | 0/1 | -29.622 | 9214.65 | 467.93 |

Partial-horizon results include an explicit unfinished-horizon penalty. Missing scores mean that input/initial validation did not complete within the budget.

## Incremental versus broad re-planning

| Method | Seed | Re-plans | Re-planning ms | Completed |
|---|---:|---:|---:|---:|
| incremental | 1 | 1 | 0.096219 | 100 |
| broad-replan | 1 | 100 | 14.925391 | 100 |
| incremental | 2 | 1 | 0.092212 | 100 |
| broad-replan | 2 | 100 | 11.252228 | 100 |
| incremental | 3 | 1 | 0.090568 | 100 |
| broad-replan | 3 | 100 | 14.498782 | 100 |
