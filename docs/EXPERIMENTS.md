# Rezultatet eksperimentale

Këto janë matje reale të programit C++ në Linux, GCC 14.2.0, build Release (-O2 në CLI). Nuk janë ekzekutime në Windows. 66 ekzekutime krahasuese dhe 6 stress tests: 72 gjithsej. Testet funksionale janë veçmas: 38/38 grupe kaluan me Python të disponueshëm.

## Protokolli

Të gjitha metodat e shkallëzimit përdorin të njëjtën hyrje/farë dhe buxhet 10 000 ms / 1024 MiB për proces. Small/Medium/Large kanë fara 1,2,3; Extreme ka vetëm farën 1 (pilot). Ablation pa pruning ka një farë për madhësi. Garbage/cache/OS load nuk izolohen; rendi i metodave nuk u randomizua, prandaj diferencat e vogla kohore nuk provojnë epërsi. Koha wall përfshin procesin, ndërsa koha JSON përfundon përpara mbylljes së daljes. Të dhënat hyrëse dhe binari kanë SHA-256; shiko environment.json dhe dataset-manifest.json. Gjeneruesi dhe komandat ruhen me projektin. Nuk është përdorur bibliotekë optimizimi.

Profili është graf i rrallë me lidhje lokale/ring dhe misione të përsëritura mes origjinave të afërta; nuk është përfaqësues i çdo galaktike. `--no-auto-supply` e mban krahasimin në misionet e deklaruara; demonstrimi i plotë teston furnizimin autonom. Horizon dhe tick janë identike për metodat e të njëjtit dataset.

## Shkallëzimi

Tabelat e plota: [measurements.md](../results/experiments/measurements.md), [CSV](../results/experiments/measurements.csv). Grafikat:

![Shkallëzimi](../results/experiments/scalability.png)

**Extreme, një matje për metodë:**

| Metoda | Horizonti | Wall ms | Peak MiB | Misione të përfunduara | Score |
|---|---|---:|---:|---:|---:|
| dijkstra-greedy | i plotë | 7950.64 | 411.59 | 47580 | 56.484 |
| constrained-greedy | i plotë | 5234.66 | 408.38 | 45574 | 56.566 |
| adaptive-greedy | i plotë | 4960.17 | 410.33 | 45574 | 56.635 |
| adaptive-hybrid | i plotë | 8806.59 | 398.93 | 39962 | 54.012 |
| adaptive-meta | i plotë | 4753.31 | 410.36 | 45574 | 56.679 |
| hybrid-no-pruning | i pjesshëm | 9214.65 | 467.93 | 0 | -29.622 |

Adaptive-meta në këtë matje përfundoi rreth 4.75 s me rreth 410 MiB peak RSS. Hibridi përfundoi rreth 8.81 s dhe plotësoi më pak misione se greedy. Utility lokale e hibridit nuk parashikon gjithmonë përfitimin e raundeve të ardhshme; prandaj **nuk pretendohet përmirësim universal**. Ndryshimet e vogla score mes adaptive-meta/adaptive-greedy përfshijnë penalitetin e kohës dhe memories, jo vetëm ndryshim të planit.

Hybrid-no-pruning e ndali kërkimin sipas buxhetit dhe nuk arriti horizontin. Score negativ përfshin mbulimin e paplotë; nuk është krahasim i drejtë i dy simulimeve të përfunduara. Kufijtë e gjendjeve dhe rezervimi 10% i kohës mbeten aktivë edhe kur `--no-pruning` përdoret.

## Rast i kontrolluar ku hibridi ndihmon

HybridOptimizationTests vendos stok/kapacitet 10 dhe tri misione me ngarkesa 10,5,5. Greedy sipas ID pranon një mision, ndërsa renditja e ngarkesave të vogla pranon dy. Testi verifikon 1 kundrejt 2 dhe kalimin adaptiv. Ky është shembull funksional, jo provë statistikore për score global.

## Riparimi lokal

Grafi ka 100 komponentë misionesh. Një mbyllje lokale prek një rrugë aktive. Me të njëjtin event, indeksi riplanifikoi 1 mision; ablation broad riprovoi 100. Të dyja përfunduan 100 misione. Mesatarja e kohës së riplanifikimit:
- incremental: 0.093000 ms, n=3.
- broad-replan: 13.558800 ms, n=3.

![Riparimi](../results/experiments/replanning.png)

Ngjarjet që shtojnë/hapin rrugë mund të shkaktojnë invalidim të gjerë. Ky eksperiment demonstron përfitimin për ndryshim lokal, jo eliminimin e kostove globale/kopjimeve të indeksit.

## Pasiguria

Tri fara në demo krahasojnë planifikimin me kohë mesatare dhe upper-bound, me dështime/kohë të rastit të aktivizuara. Këta skenarë dhanë nga 4 misione të përfunduara dhe 0 të dështuara për të dyja mënyrat; nuk demonstrojnë avantazh robust. Testet RobustPlanningTests dhe StochasticFlightTests kontrollojnë veçmas afatet, farat dhe dështimet. Nuk duhet të nxirret përfundim për probabilitetin e përgjithshëm të dështimit nga vetëm tri fara.

## Stress: rritja e etiketave Pareto

Dy grafe diamond kanë 12 ose 18 shtresa. Çdo shtresë shkëmben karburant me kohë, ndërsa distanca është e barabartë. Kështu rritet numri i etiketimeve jo të dominuara edhe pse grafi ka vetëm 37/55 nyje. Buxheti është 500 ms /256 MiB dhe deri 500 000 gjendje/etiketa. Krahason H=16 me H=4096 dhe me dominimin e çaktivizuar.

| Shtresa | Metoda | Wall ms | Nyje/etiketa të zgjeruara | Status |
|---:|---|---:|---:|---|
| 12 | bounded | 4.46 | 385 | completed |
| 12 | wide | 22.26 | 6145 | completed |
| 12 | wide-no-dominance | 27.41 | 12286 | completed |
| 18 | bounded | 3.17 | 673 | completed |
| 18 | wide | 452.93 | 38773 | budget_exhausted |
| 18 | wide-no-dominance | 456.64 | 83870 | budget_exhausted |

Në 18 shtresa, zgjerimi i frontier-it deri 4096 etiketa për nyje konsumoi buxhetin; H=16 e kufizoi kërkimin. Çmimi është humbja e provës së optimalitetit dhe mundësisht e fizibilitetit në raste të tjera. Horizonti i këtij stress test-i është 1 ditë dhe më i shkurtër se fluturimi: **0 misione të përfunduara është e pritur**. Këtu krahasohet puna e kërkimit, jo mbijetesa apo përfundimi i misioneve. Një matje për konfigurim; jo mesatare statistikore.

## Kufizimet dhe përfundimi

Për këto hyrje sparse, adaptive-meta ruan koston e greedy për grupe të mëdha dhe përdor hibridin në grupe të vogla. Pruning-u dhe invalidimi lokal ulin punën, ndërsa frontier Pareto i gjerë tregon sjelljen e keqe eksponenciale. Ka matje të budget stop dhe test të hard memory cap, por koha kooperative nuk garanton kufi absolut për çdo hyrje. Rezultatet e Windows-it dhe dataset-et e fshehta duhet të kontrollohen veçmas.

Për riprodhim: `python scripts/benchmark.py --binary build-final/chronos_nexus.exe --output results/windows --datasets .benchmark-data`; stress: `python scripts/stress_benchmark.py --binary build-final/chronos_nexus.exe --output results/windows-stress`. Matplotlib gjeneron vetëm grafikat.
