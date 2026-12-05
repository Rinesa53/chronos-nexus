#!/usr/bin/env python3
"""Generate deterministic, streaming CNX datasets without optimization libraries."""
import argparse
import hashlib
import json
import random
from pathlib import Path

SIZES = {"small": (100, 500, 50), "medium": (1000, 10000, 500),
         "large": (10000, 100000, 5000), "extreme": (100000, 1000000, 50000)}

def generate(path, size="small", seed=1, counts=None):
    n, e, m = counts or SIZES[size]
    if n < 4 or e < n or e > n * (n - 1) or m < 0:
        raise ValueError("Invalid dataset dimensions")
    rng = random.Random(seed)
    ships = max(1, m // 10)
    groups = max(1, (ships + 2) // 3)
    bases = [((group * max(3, n // groups)) % (n - 1)) + 1 for group in range(groups)]
    source_nodes = set(bases) | {base + 1 for base in bases}
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    edges_written = 0
    with path.open("w", encoding="utf-8", newline="\n") as out:
        out.write("CHRONOS_NEXUS 1\nSIMULATION 10 1 10\n")
        for name, importance, essential in [("food",1,1),("water",1.2,1),("energy",0.5,0),
                ("fuel",0.8,0),("medicine",2,0),("rare_minerals",1.5,0),("construction_materials",1,0)]:
            out.write(f'RESOURCE "{name}" {importance} {essential}\n')
        for i in range(1, n + 1):
            kind = 2 if i % 25 == 0 else (1 if i % 10 == 0 else 0)
            pop = 0 if kind == 2 else (100 if kind == 1 else 1000)
            stock = 1000 if i in source_nodes else (3 if kind == 1 else 100)
            production = 1 if i % 7 == 0 else 0
            consumption = 1 if pop else 0
            out.write(f'PLANET {i} "P{i}" {kind} {i % 1000} {i // 1000} {pop} 1 1 {1 + i % 5}\n')
            out.write(f'STOCK {i} "food" {stock} {production} {consumption} 2000\n')
            if i <= min(10, n):
                out.write(f'STOCK {i} "water" 100 1 1 200\n')
                out.write(f'STOCK {i} "energy" 100 2 1 200\n')
        degree, extra = divmod(e, n)
        for i in range(1, n + 1):
            count = degree + (1 if i <= extra else 0)
            targets = set()
            step = 1
            while len(targets) < count:
                offset = (step + 1) // 2 * (1 if step % 2 else -1)
                target = (i - 1 + offset) % n + 1
                step += 1
                if target == i or target in targets:
                    continue
                targets.add(target)
                distance = 1 + rng.random() * 0.1
                risk = rng.random() * 0.05
                wormhole = int(edges_written % 997 == 0)
                out.write(f'ROUTE {i} {target} {distance:.8f} 1 0.5 {risk:.8f} 30 {1-risk/5:.8f} 1 {wormhole} 0.8 1.5\n')
                edges_written += 1
        for i in range(ships):
            base = bases[min(i // 3, len(bases)-1)]
            out.write(f'SHIP {i+1} "S{i+1}" {base} 30 100 100 1 0.995 0 1 2 "cargo" "medical"\n')
        for i in range(m):
            ship = i % ships
            round_number = i // ships
            base = bases[min(ship // 3, len(bases)-1)]
            origin, destination = (base, base+1) if round_number % 2 == 0 else (base+1, base)
            amount = 5 + rng.randrange(16)
            out.write(f'MISSION {i+1} {origin} {destination} "food" {amount} {min(20, round_number+4)} 1 1 1 "cargo"\n')
        if ships:
            out.write('FLEET 1 "Primary fleet" ' + str(min(ships, 100)) + ' ' + ' '.join(str(i+1) for i in range(min(ships,100))) + '\n')
        # The changed route is known to exist for every generated size.
        out.write('EVENT 1 2 "Pirate blockade" 1 ROUTE_AVAILABILITY 1 2 0\n')
        out.write('EVENT 2 4 "Route reopened" 1 ROUTE_AVAILABILITY 1 2 1\n')
        out.write('EVENT 3 3 "Production drop" 0.6 RATE_CHANGE 7 "food" 0.4 1\n')
        out.write('END\n')
    digest = hashlib.sha256()
    with path.open("rb") as file:
        for block in iter(lambda: file.read(1024*1024), b""):
            digest.update(block)
    return {"path":str(path), "size":size, "seed":seed, "planets":n, "routes":edges_written,
            "missions":m, "spacecraft":ships, "sha256":digest.hexdigest(), "bytes":path.stat().st_size}

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--size", choices=SIZES, default="small")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--output", required=True)
    parser.add_argument("--planets", type=int)
    parser.add_argument("--routes", type=int)
    parser.add_argument("--missions", type=int)
    args = parser.parse_args()
    custom = None
    if any(value is not None for value in (args.planets,args.routes,args.missions)):
        if any(value is None for value in (args.planets,args.routes,args.missions)):
            parser.error("Supply all three custom dimensions")
        custom = (args.planets,args.routes,args.missions)
    print(json.dumps(generate(args.output,args.size,args.seed,custom),indent=2))

if __name__ == "__main__":
    main()
