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

Për këto hyrje sparse, adaptive-meta ruan koston e greedy për grupe të mëdha dhe përdor hibridin në grupe të vogla. Pruning-u dhe invalidimi lokal ulin punën, ndërsa frontier Pareto i gjerë tregon sjelljen e keqe eksponenciale. Ka matje të budget stop dhe test të hard memory cap, por koha kooperative nuk garanton kufi absolut për çdo hyrje. Matjet në Windows paraqiten në seksionin e auditimit, veçmas nga kjo seri Linux.

Për riprodhim: `python scripts/benchmark.py --binary build-final/chronos_nexus.exe --output results/windows --datasets .benchmark-data`; stress: `python scripts/stress_benchmark.py --binary build-final/chronos_nexus.exe --output results/windows-stress`. Matplotlib gjeneron vetëm grafikat.

## Auditimi në Windows

Kjo seri prej 85 matjesh paraprin optimizimin e rastit Extreme.

Seria kryesore përfshiu 64 prova shkallëzimi, 6 riplanifikimi, 6 pasigurie, 3 krahasime të kalimeve hibride dhe 6 prova adversariale. Shkallëzimi përdori 10 000 ms dhe 1 024 MiB për proces, `--summary` dhe `--no-auto-supply`. Metodat kryesore përdorën të njëjtat hyrje me farat 1, 2 dhe 3. Krahasimi pa pruning përdori farën 1. Koha e procesit përfshin nisjen, leximin, simulimin dhe daljen.

| Madhësia | Prova | Hyrje të lexuara plotësisht | Horizonte të plota | Koha e procesit (ms) |
|---|---:|---:|---:|---:|
| Small | 16 | 16 | 16 | 53.2–255.9 |
| Medium | 16 | 16 | 16 | 629.4–1 189.9 |
| Large | 16 | 16 | 15 | 7 059.2–9 078.5 |
| Extreme | 16 | 0 | 0 | 9 122.0–9 276.9 |

Të 85 proceset kthyen JSON të vlefshëm brenda buxhetit të tyre kohor. Nga këto, 66 arritën horizontin dhe 19 u ndërprenë nga buxheti. Extreme u ndal gjatë leximit në të 16 provat standarde. Në një provë të veçantë me 120 000 ms, të njëjtën hyrje Extreme me farën 1 dhe 1 024 MiB, adaptive-meta arriti horizontin për 58.61 s, me 402.74 MiB working set kulmor dhe 45 574 misione të përfunduara.

| Kufiri i kalimeve | Misione të përfunduara | Pikë | Gjendje | Koha e procesit (ms) | Peak MiB |
|---:|---:|---:|---:|---:|---:|
| 1 | 1 | 64.980 | 6 | 28.52 | 4.71 |
| 2 | 2 | 69.972 | 16 | 43.28 | 4.72 |
| 3 | 2 | 69.972 | 26 | 23.36 | 4.75 |

Rasti i kontrolluar përdor të njëjtin stok dhe ngarkesat 10, 5 dhe 5. Kalimi i dytë rriti numrin e misioneve. I treti shtoi gjendje të eksploruara pa shtuar misione. Kohët e tabelës vijnë nga një matje e vetme për secilin kufi dhe përfshijnë nisjen e procesit. Në Large, mesatarja e tri farave për adaptive-hybrid ishte 55.121 pikë dhe 182 254 gjendje. Adaptive-greedy dha 56.621 pikë dhe 51 838 gjendje.

Në riparimin lokal, të dyja metodat përfunduan 100 misione në secilën nga tri provat. Metoda inkrementale bëri 1 riplanifikim dhe metoda e gjerë 100, me mesatare përkatëse 0.2653 ms dhe 28.9279 ms për gjithë riparimet. Te grafi me 18 shtresa, frontieri i ngushtë arriti horizontin me 673 gjendje. Dy konfigurimet e gjera u ndalën në 478.10 dhe 478.88 ms, me buxhet 500 ms. Në provat stokastike të dyja politikat përfunduan nga 4 misione për farë dhe patën 0 dështime të vrojtuara.

Pas rifillimit, u përdorën i njëjti binar, të njëjtat fara dhe të njëjtët kufij. Hyrjet e mëdha mund të rigjenerohen nga manifesti me SHA-256. Working set-i kulmor mat memorien rezidente. Windows Job Object kufizon memorien e konfirmuar të procesit. [Arkivi i matjeve Windows](../results/verification/windows-audit.json)

![Shkallëzimi në Windows](../results/verification/windows-scalability.png)

![Riplanifikimi në Windows](../results/verification/windows-replanning.png)

## Profilizimi Extreme në Windows

Profilizuam të njëjtat hyrje me 100 000 planetë, 1 000 000 rrugë dhe 50 000 misione. SHA-256 për farat 1, 2 dhe 3 përputhet me manifestin e auditimit. Krahasimi kryesor përdor adaptive-meta, `--summary`, `--no-auto-supply`, 10 000 ms dhe 1 024 MiB. Koha e procesit përfshin nisjen dhe daljen. Gjenerimi i hyrjes bëhet para matjes.

| Fara | Para me 10 s | Pas me 10 s, Release | Horizonti pas | Misione të përfunduara pas |
|---:|---|---:|---:|---:|
| 1 | 9.200 s, ndalim te hyrja | 7.342 s | 10/10 ditë | 45 574 |
| 2 | 9.223 s, ndalim te hyrja | 7.453 s | 10/10 ditë | 45 579 |
| 3 | 9.147 s, ndalim te hyrja | 7.813 s | 10/10 ditë | 45 506 |

Në farën 1, leximi dhe dekodimi fillimisht morën 8.92 s, ndërsa grafi pjesërisht i ndërtuar mori 0.19 s. Për të matur edhe fazat pas hyrjes, përdorëm një provë diagnostikuese me farën 1 dhe 120 s në të dy versionet. Tabela e mësipërme përdor vetëm buxhetin 10 s.

| Faza e provës diagnostikuese | Para (s) | Pas (s) |
|---|---:|---:|
| Lexim dhe parsing | 66.843 | 2.246 |
| Ndërtim dhe validim i grafit | 0.682 | 0.693 |
| Inicializim | 0.243 | 0.156 |
| Planifikim, furnizim dhe riparim | 3.237 | 2.813 |
| Simulim pa planifikimin | 2.550 | 1.975 |
| Shkrim JSON në modalitetin summary | 0.083 | 0.087 |
| Procesi i plotë | 74.031 | 8.276 |

U optimizua fillimisht leximi i rekordeve të shpeshta CNX. Dekodimi i shpejtë dhe ai ekzistues kalojnë në të njëjtat kontrolle të modelit. Matjet pas parser-it nxorën planifikimin dhe simulimin si kostot kryesore. Dijkstra tani ruan të dhënat e kërkimit në një hartë dhe simulimi ripërdor projeksionin e burimit. Furnizimi përmbledh angazhimet një herë për kërkesë, duke ruajtur rezervat sipas donatorit. JSON-i kodon numrat me saktësi të rikthyeshme dhe shkruan tekstin në blloqe.

Në provën diagnostikuese u përfunduan 45 574 misione në çdo version. Statistikat e simulimit dhe të kërkimit përputhen pasi përjashtohen koha, memoria dhe pikëzimi që varet prej tyre.

### Prova me JSON të plotë dhe furnizim automatik

Me të njëjtën farë 1, buxhet 10 s dhe dalje përmes stdout, prova përfundimtare Release zgjati 10.808 s dhe prodhoi 59 005 120 bajte JSON të vlefshëm. Profili i të njëjtit version zgjati 10.512 s. Ora arriti ditën 10 me 45 574 misione të përfunduara. Kontrolli kooperativ u aktivizua gjatë planifikimit të furnizimit dhe rezultati mbajti statusin `budget_exhausted`. Shkrimi i JSON-it në provën e instrumentuar mori 1.087 s. Konfigurimi i plotë e tejkaloi afatin 10 s.

[Matjet sipas farës, fazës dhe versionit](../results/verification/windows-extreme-profile.json)

## Verifikimi Extreme për dorëzim

Konfigurimi Release me **furnizim automatik dhe JSON të plotë** arriti horizontin në të tria provat me 10 000 ms dhe 1 024 MiB. Hyrjet kishin 100 000 planetë, 1 000 000 rrugë dhe 50 000 misione. SHA-256 për secilën farë u krahasua me manifestin ekzistues. Hyrja u gjenerua para nisjes së matjes dhe bajtet iu dërguan programit përmes stdin. Koha e matur përfshin leximin dhe daljen JSON në stdout.

| Fara | Koha e procesit | Horizonti | Misione të përfunduara | Gjendje të eksploruara | Peak MiB |
|---:|---:|---:|---:|---:|---:|
| 1 | 6.237 s | 10/10 ditë | 45 574 | 520 683 | 422.86 |
| 2 | 8.878 s | 10/10 ditë | 45 579 | 535 936 | 421.99 |
| 3 | 7.208 s | 10/10 ditë | 45 506 | 524 050 | 422.75 |

Në kontrollin paraprak të furnizimit, një kërkim mbrapsht nga destinacioni kufizon origjinat e mundshme. Ai përdor kohën më të shkurtër të një segmenti dhe shpejtësinë e anijes më të shpejtë. Mundësitë e mbetura kalojnë në kërkimin ekzistues me karburant, kapacitet, besueshmëri dhe rezervime. [Argumenti i korrektësisë dhe kompleksiteti](ALGORITHMS.md#furnizimi-parandalues)

Matjet e ndërmjetme në të njëjtën mënyrë hyrjeje tregonin ndalim gjatë furnizimit. Kërkimi i kufizuar sipas afatit dhe ulja e alokimeve zvogëluan punën e kryer para daljes së plotë. Në krahasimin përmbledhës, të njëjtat tri fara ruajtën statistikat e simulimit dhe kërkimit pasi përjashtohen koha, memoria dhe pikëzimi që varet prej tyre.

[Provat e dorëzimit dhe matjet ndërmjetëse](../results/verification/windows-extreme-delivery.json)
