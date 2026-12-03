# Chronos Nexus

Simulator dhe optimizues autonom i një civilizimi ndëryjor, në C++20. Projekti kombinon rrugëzim në graf dinamik, planifikim misionesh, rezervime ngarkese/stoku, parashikim burimesh, ndërtim infrastrukture dhe riparim të planeve pas ngjarjeve. Nuk përdor bibliotekë të jashtme optimizimi.

## Ekzekutimi në Windows

Nga dosja e projektit në PowerShell, ekzekuto vetëm komandën brenda bllokut, pa tekstin `PS C:\...>`:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_windows.ps1
```

Skripti përdor MSYS2 UCRT64 nëse ekziston te `C:\msys64\ucrt64\bin`, konfiguron një dosje të re `build-final`, ndërton me një proces, ekzekuton testet dhe demonstrimin. Ndryshimi i PATH vlen vetëm për procesin; nuk kërkon administrator. CMake, Ninja dhe GCC duhet të jenë të instaluar. Python 3 është opsional për testet C++; nevojitet për testin e integrimit dhe eksperimentet.

Për importimin e 16 commit-eve në projektin ekzistues me Git bundle, shiko [FILLIMI.md](FILLIMI.md). Për Linux:

```bash
cmake -S . -B build-final -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-final --parallel 2
ctest --test-dir build-final --output-on-failure
./build-final/chronos_nexus --input datasets/demo.cnx --output results/demo-local.json --time-ms 5000 --memory-mb 512
```

## Hyrja dhe dalja

Hyrja është formati tekstual CNX v1: planetë/koloni/stacione, rrugë të drejtuara, burime me rëndësi, anije dhe flotë, misione, projekte dhe ngjarje. Për gramatikën, njësitë dhe shembullin shiko [docs/INPUT_OUTPUT.md](docs/INPUT_OUTPUT.md) dhe [datasets/demo.cnx](datasets/demo.cnx). Nuk pretendohet përputhje me një format të fshehtë ende të papublikuar nga profesori; për një format tjetër duhet adapter hyrjeje.

Dalja JSON përmban planin e civilizimit, caktimet e anijeve, shpërndarjen e burimeve, oraret, rrugët, vendimet e infrastrukturës, mungesat e parashikuara, riplanifikimet, pikët dhe statistikat. `--summary` ruan statistikat dhe heq listat e mëdha për eksperimente. Rezultati i ndërprerë shënon `budget_exhausted`/`memory_exhausted`; pa inicializim të plotë jepet vetëm raport minimal.

```powershell
.\build-final\chronos_nexus.exe --input datasets/demo.cnx --output results/demo-local.json --route adaptive --strategy adaptive --stochastic --robust --seed 42 --time-ms 5000 --memory-mb 512
python scripts/validate_result.py results/demo-local.json
```

## Algoritmet dhe kontributi i projektit

1. Dijkstra me peshë të përbërë për rrugët pa kufizime shtesë.
2. Kërkim me shumë etiketa Pareto, kufizim gjendjesh dhe prerje për karburant, afat, besueshmëri dhe kapacitet.
3. Planifikim greedy me renditje sipas prioritetit dhe konkurrencë për stok/anije/rrugë.
4. Programim dinamik 0/1 knapsack për infrastrukturën, me kalim te greedy kur tabela është shumë e madhe.
5. Simulator me radhë prioriteti dhe indeks varësish për riparim të planeve të prekura.

**Kontributi i propozuar:** kombinimi adaptiv i rrugëzimit të shpejtë me riparim të kufizuar dhe planifikimit hibrid me tri renditje, të gjitha nën një buxhet të përbashkët, me rezervime stoku/rruge që mbahen edhe gjatë riplanifikimit. Ky është ndryshim i algoritmeve standarde për këtë problem; nuk pretendohet zbulim i një algoritmi të ri në literaturë. Studenti duhet ta kuptojë, të shpjegojë zgjedhjet dhe të deklarojë ndihmën sipas rregullave të lëndës.

Modaliteti adaptiv provon Dijkstra, kontrollon fizibilitetin dhe përdor kërkimin me etiketa nëse duhet. Për planifikimin zgjedh hibridin vetëm kur ka deri 16 misione dhe 16 anije dhe të paktën 10 ms në dispozicion; për raste të tjera përdor greedy. Pragu është heuristik dhe i dokumentuar, pa garanci optimaliteti global. Hibridi mund të humbasë ndaj greedy në pikët përfundimtare.

## Formalizimi, korrektësia dhe kompleksiteti

Shiko [docs/ALGORITHMS.md](docs/ALGORITHMS.md): modeli matematik, strukturat, pseudokodi, argumentet e korrektësisë, kompleksiteti kohor/hapësinor dhe vështirësia NP. [docs/SCORE.md](docs/SCORE.md) përcakton funksionin objektiv, normalizimet, mbijetesën dhe supozimet.

## Eksperimentet dhe riprodhimi

Përmasat minimale të gjeneruara janë:

| Madhësia | Nyje | Rrugë | Misione |
|---|---:|---:|---:|
| Small | 100 | 500 | 50 |
| Medium | 1 000 | 10 000 | 500 |
| Large | 10 000 | 100 000 | 5 000 |
| Extreme | 100 000 | 1 000 000 | 50 000 |

```powershell
python scripts/benchmark.py --binary build-final/chronos_nexus.exe --output results/windows --datasets .benchmark-data
python -m pip install matplotlib
python scripts/plot_results.py --results results/windows
```

Matplotlib nevojitet vetëm për grafikat, jo për simulatorin. Gjeneruesi përdor fara të riprodhueshme dhe ruan SHA-256 të hyrjeve. Matjet e përfshira janë reale nga Linux/GCC; nuk përfaqësojnë shpejtësinë e Windows-it tënd. Shiko [docs/EXPERIMENTS.md](docs/EXPERIMENTS.md), tabelat dhe grafikat te `results/experiments/`. Përfundimet janë të kufizuara nga këto skenarë dhe numri i përsëritjeve. Extreme ka një farë, jo interval besueshmërie.

## Buxheti i kohës dhe memories

`--time-ms` kontrollon një afat kooperativ me kontrolle në ciklet e kërkimit, hyrjes dhe simulimit. 10% rezervohet për përfundim/dalje. Operacionet atomike, renditjet dhe shkrimi JSON mund ta tejkalojnë afatin: kjo **nuk është garanci hard real-time**. Raportohet koha e matur. Kufiri i memories është i detyrueshëm nga OS: virtual address space me RLIMIT_AS në Linux; committed process memory me Job Object në Windows. Kontrolli i hershëm përdor 85% dhe matje periodike. Peak memory i raportuar është RSS/working set, pra nuk është e njëjta madhësi si kufiri i adresave virtuale. `--memory-mb 0` çaktivizon kufirin. Zgjidh buxhet mjaftueshëm të madh për vetë hyrjen.

## Kufizimet dhe përfundimi

Algoritmet greedy/hibrid dhe kufijtë e etiketave mund të mos gjejnë zgjidhjen më të mirë, madje mund të humbasin një rrugë fizibile. Rezervimi i kapacitetit është konservativ përgjatë rrugës së planifikuar. Nuk ka zhvendosje bosh automatike të anijeve, refurnizim karburanti apo fizika të formacioneve të flotës. Parashikimi përdor norma konstante ndërmjet ngjarjeve. Mungesat dhe politikat e furnizimit kanë kufij pune; jo çdo mungesë parandalohet. Regjistri historik dhe përditësimi i burimeve mund të dominojnë kohën për skenarë shumë të mëdhenj.

Për kërkesat dhe çfarë mbetet për verifikim para dorëzimit shiko [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md). Testet dhe demonstrimi janë provë për rastet e kontrolluara, jo certifikatë për çdo galaktikë. Demonstrimi përfundimtar në Windows, kontrolli kundrejt tekstit të fundit të profesorit dhe prezantimi personal mbeten të nevojshëm.

---

# Raporti teknik i plotë

Autori/ekipi, lënda dhe semestri: plotësoji para dorëzimit.

# Modeli dhe algoritmet

## Modeli matematik

Në kohën t, galaktika është graf i drejtuar G(t)=(V(t),E(t)). Nyja v ka lloj planet/koloni/stacion, popullsi P_v, teknologji, mbrojtje, stok s_vr, prodhim p_vr, konsum c_vr dhe kapacitet magazinimi k_vr. Harku e ka distancë d_e, kohë mesatare/interval [a_e,b_e], karburant f_e, rrezik q_e, kapacitet C_e dhe besueshmëri rho_e. Harku i mbyllur nuk është i përdorshëm.

Anija h ka vendndodhje, shpejtësi v_h>0, ngarkesë K_h, karburant F_h, besueshmëri rho_h, aftësi, kohë disponueshmërie dhe kosto operative. Misioni m=(o,d,r,A,D,priority,importance,capabilities) kërkon sasinë A të burimit r para D. Projekte infrastrukture j kanë kosto të plotë b_j>0, vlerë strategjike u_j dhe kohë përfundimi tau_j.

Vendimet përfshijnë x_mh∈{0,1}, itinerarin P_mh, kohën e nisjes, ngarkesat e rezervuara dhe y_j∈{0,1}. Kufizimet kryesore:

- Çdo mision ka më së shumti një anije aktive; anija ka më së shumti një fluturim aktiv.
- A≤K_h, stok i lirë≥A, aftësitë përfshijnë kërkesat dhe anija gjendet te origjina.
- Shuma e karburantit të rrugës≤F_h; nisja+shuma e kohës/v_h≤D.
- rho_h * produkt(rho_e)≥rho_min; rrugët e mbyllura përjashtohen.
- Ngarkesat e rezervuara në çdo hark+A≤C_e; rezervimet e stokut nuk lejojnë shpenzim të dyfishtë.
- Shuma b_j*y_j≤B; efektet e projekteve zbatohen vetëm në përfundim.

Objektivi final është score në SCORE.md. Rrugëzimi përdor surrogate additive w_d*Σd+w_f*Σf+w_t*Σtime+w_q*Σq, me pesha jo negative. Ky surrogate nuk është identik me maksimizimin e score të civilizimit.

## Strukturat

Galaxy përdor `std::unordered_map<int,Planet>` dhe listë fqinjësie në unordered_map; gjetja e nyjës O(1) në mesatare, O(V) në rastin e keq të hash-it, skanimi i fqinjëve O(deg(v)). Dijkstra përdor priority_queue min, distanca dhe prindër. Router-i i kufizuar ka etiketat me prind, cost/fuel/time/loss dhe frontier hash sipas nyjës. Rezervimet janë map të çifteve (from,to) dhe (planet,resource). Indeksi i varësive ruan drejtimet mision→varësi dhe varësi→misione. Ngjarjet përdorin heap me çelës (kohë,sekuencë), ID unike dhe token për të shpërfillur ngjarje të vjetra. DP mban O(B) vlera dhe O(FB) bajte rindërtimi.

## Pseudokod

```text
ROUTE(g,h,m,budget):
  në adaptive: p ← Dijkstra me peshat e përbëra
  nëse p kalon validimin e misionit: kthe p
  frontier[origin] ← {(cost=0,fuel=0,time=0,loss=0)}
  sa heap jo bosh dhe buxheti/kufijtë lejojnë:
    nxirr etiketën me cost më të vogël
    për çdo hark të hapur:
      krijo etiketë me loss += -log(rho_edge)
      prite nëse shkel fuel/time/reliability/capacity
      prite nëse dominohet nga etiketë ekzistuese
      ruaj në frontier/heap, duke zbatuar kufijtë
  kthe rrugën më të mirë të gjetur dhe statusin e provës/kufizimit

SCHEDULE(g,ships,missions):
  rendit misionet sipas priority, importance, deadline, ID
  grupo anijet sipas origjinës
  provo çiftet e vlefshme brenda kufirit të kandidatëve
  zgjidh kandidatin më të mirë, rezervo anije/stok/hark
  HYBRID: përsërit me small-cargo dhe value-density
  kthe planin me utility më të lartë, pastaj cost më të ulët

SIMULATE(T):
  deri T ose ndalim nga buxheti:
    t ← minimumi i ngjarjes, përfundimit të ndërtimit, tick-ut, T
    përditëso burimet fizikisht deri t
    zbato ngjarjet e asaj kohe sipas rendit të përcaktuar
    gjej misionet e prekura nga indeksi i varësive
    anulo/riplanifiko planet në pritje; fluturimin riparoje te nyja tjetër
    gjenero furnizime parandaluese të kufizuara dhe cakto misionet pending
```

Hybrid përdor deri tri renditje: prioritet; ngarkesë më e vogël; dendësi vlere. Utility=Σ importance*(1+priority), me barazime sipas kostos. Ndryshimi i rendit mund të lirojë kapacitete për dy misione në vend të njërit. Nuk është kërkim shterues i renditjeve dhe nuk garanton score më të lartë.

## Argumentet e korrektësisë

Dijkstra është optimal për kostot additive jo negative kur përfundon pa ndërprerje. Nxjerrja përfundimtare e nyjës nga min-heap jep distancën minimale, sepse çdo zgjatje ka kosto jo negative. Rruga e tij mund të shkelë karburantin/afatin: kontrolli i misionit dhe fallback e trajtojnë këtë, jo prova e Dijkstra-s.

Etiketa (cost,fuel,time,loss) dominon tjetrën në të njëjtën nyje kur nuk është më e madhe në asnjërën përmasë. Çdo vazhdim i njëjtë jo negativ ruan dominimin, prandaj heqja e etiketës së dominuar është e sigurt në modelin statik të kërkesës. Kufijtë maxLabels/maxStates/maxPerNode nuk kanë këtë garanci: `optimal=false`/`labelsPruned` e bëjnë të qartë. Besueshmëria shndërrohet me -log në kufi aditiv. Produkti supozon dështime të pavarura.

Greedy ruan fizibilitetin e planit përmes validimit dhe rezervimeve pas çdo caktimi; nuk provon optimalitet. Pranimi i një plani në simulator kontrollohet përsëri. Ngarkimi bëhet një herë; riparimi në fluturim nuk shton ngarkesë/karburant. Ndryshimi i një nyje/harku gjen përdoruesit e tij përmes indeksit; hapja/shtimi i rrugëve përdor invalidim më konservativ sepse mund të krijojë rrugë të reja për këdo.

DP 0/1 përdor rekurrencën dp[b]=max(dp[b],dp[b-cost]+value) me b në zbritje: çdo projekt përdoret më së shumti një herë. Rindërtimi ndjek tabelën take. Optimaliteti vlen vetëm për vlerat additive dhe buxhetin e plotë, kur DP përfundon dhe nuk përdoret fallback. Efektet e ndërvepruara të projekteve verifikohen te ConstructionSimulator; plani i pavlefshëm riparohet greedy dhe humb provën e optimalitetit. Projekti mund të përfundojë pas horizontit: kostot/zgjedhja raportohen, por efekti ende nuk hyn në gjendjen finale.

## Kompleksiteti

V=nyje, E=harqe, M=misione, S=anije, F=projekte, B=buxhet i plotë infrastrukture, L=etiketa të krijuara, H=etiketa të mbajtura për nyje, C=çifte të provuara, Q=ngjarje, K=riplanifikime të prekura, R=burime për nyje. Kostot e mëposhtme janë algoritmike; bajtet e historikut/daljes shtohen veçmas.

| Komponenti | Rast i mirë | Mesatar (varet nga hyrja) | Rast i keq / kufi | Hapësira shtesë |
|---|---|---|---|---|
| Dijkstra | origin=destination: O(1) në mesatare | nën-grafi i arritur | O((V+E)log(V+E)) me hash mesatar dhe heap lazy | O(V+E) lazy heap |
| Router me etiketa | ndalim/rrugë direkte | varet nga frontier Pareto | pa kufij eksponencial; me kufij rreth O(L*Δ*(H+log L+log V)) | O(L+VH) |
| Greedy | pa misione/çifte | origjinat ulin C | O(M log M+S log S+C*(routeCost+pathValidation)+reservations); pa kufi C≤M*S | O(M+S+E+rezervime+rrugë) |
| Hybrid | një kalim i mundur | deri 3 kalime | deri 3*greedy, buxhet/kandidat i përbashkët | disa plane dhe rezervime |
| Knapsack | F=0: O(1) pas validimit | O(FB) në modalitetin DP | O(FB); fallback O(F log F) | O(FB); fallback O(F) |
| Event heap | pa event: O(1) | O(log Q) për futje/heqje | O(Q log Q)+efektet | O(Q+historik) |
| Repair | varësi pa përdorues | K shumë më i vogël se M | O(K*routeCost)+indeksim/kopjim i gjendjes; broad K=M | indekset dhe staging |
| Burimet | bosh: O(1) | çdo hap skanon gjendjen | rreth O(VR) me hash mesatar për timestamp | O(VR)+historik |

Δ është shkalla maksimale dalëse; kontrolli i rrugës përdor skanim fqinjësh, prandaj mos e zëvendëso automatikisht pathValidation me O(gjatësi) në graf me shkallë të lartë. Map/set shtojnë faktorë logaritmikë. Për unordered_map, përplasjet patologjike të hash-it mund të shtojnë faktor O(V) te lookup-et e grafit/distancave; kufijtë e tabelës për Dijkstra supozojnë hash mesatar, jo garanci kundër hyrjes kundërshtare. Nuk ekziston një mesatare universale pa shpërndarje hyrjeje; mesataret empirike janë në EXPERIMENTS.md. Kufijtë kooperativë nuk e bëjnë kompleksitetin real O(1).

## NP-hard dhe kompromiset

Nënproblemi i infrastrukturës përmban 0/1 knapsack, prandaj problemi i përgjithshëm është NP-hard (knapsack është dobët NP-hard dhe DP pseudo-polinomial në B). Rrugët me disa kufizime burimesh dhe kombinimi i caktimit/orareve shtojnë vështirësi. Dijkstra nuk e zgjidh këtë problem të përgjithshëm. Strategjia praktike përdor zgjidhje të shpejta të vlefshme, dominim, kufij gjendjesh, buxhet të përbashkët dhe riparim lokal. Nuk jep certifikatë optimumi global.


# Funksioni objektiv dhe supozimet

Implementimi është `include/CivilizationScore.h`. Çdo faktor normalizohet në [0,1]; r(x,y)=clamp(x/y,0,1) për y>0, përndryshe 0. Koeficientët janë zgjedhje të këtij projekti, jo koeficientë të konfirmuar të vlerësuesit të profesorit. Mund të ndryshohen përmes ScoreConfig në C++.

```text
benefits = 35*survival +25*security +10*growth +10*science +5*expansion +15*missionSuccess
penalties = 30*shortage +10*waste +5*transport +3*fuel +5*risk +2*energy +20*failures +5*compute
score = benefits*coverage - penalties -20*(1-coverage)
```

Coverage=min(simulationTime/evaluationHorizon,1), ose 1 për horizont zero. Rezultatet me horizont të papërfunduar nuk janë të krahasueshme drejtpërdrejt me një simulim të plotë pa treguar coverage.

| Faktor | Përkufizimi |
|---|---|
| survival | popullsia aktuale/(popullsia aktuale+vdekje të regjistruara nga mungesat); 1 kur të dyja zero |
| security | mesatare me peshë max(1,popullsi)*rëndësi e mbulimit të nevojave esenciale për 10 ditë; mbulim 1 kur prodhimi≥konsumi |
| growth, science, expansion | max(current-baseline,0)/(baseline+max(current-baseline,0)+1), për prodhim të peshuar, teknologji dhe numër kolonish |
| missionSuccess, failures | vlera e misioneve të përfunduara/dështuara ndaj vlerës së të gjitha misioneve; vlera=max(1,importance)*(1+max(0,priority)) |
| shortage | mungesa e peshuar/(konsumi i kërkuar i peshuar+1) |
| waste | (humbjet e magazinimit të peshuara+ngarkesë e humbur)/(prodhim i peshuar+ngarkim+humbje+1) |
| transport, fuel, risk, energy | shuma reale/1000, /1000, /100, /1000, me clamp |
| compute | mesatare e pjesës së buxhetit kohor dhe peak-memory/buxhetit; pa kufi memorie përdoret vetëm koha |

Burimet kanë rëndësi eksplicite në CNX. Food/water esenciale përdoren në demo; profili i gjeneruar deklaron edhe energy, minerals, fuel, medicine, technology. Kosto, distanca, karburanti dhe rreziku regjistrohen kur fluturimi i realizon. Kufizimet fizike kontrollohen veçmas nga score.

## Arsyetimi i koeficientëve

Survival 35 dhe security 25 kanë peshat më të larta, sepse ruajtja e popullsisë dhe furnizimi esencial janë kusht për zhvillim. Growth/science nga 10 nxisin zhvillimin pa sakrifikuar nevojat bazë; expansion 5 nuk shpërblen kolonizimin e pakufizuar në dëm të kolonive ekzistuese. Mission success 15 njeh detyrat e përfunduara. Shortage 30 dhe failure 20 dekurajojnë vendime që duken të lira por dëmtojnë civilizimin; waste 10 penalizon shpenzimin pa dobi. Transport/fuel/risk/energy 5/3/5/2 ndajnë koston operative, kurse compute 5 krijon preferencë për efikasitet ndërmjet planeve të ngjashme. Këto janë hipoteza dizajni, jo pesha të kalibruara nga preferencat reale ose nga profesori. Analiza e ndjeshmërisë ndaj peshave është punë e ardhshme; koeficientët e konkursit mund të ndryshojnë.

## Dinamika e popullsisë dhe burimeve

Për interval me norma konstante: stoku ecën me prodhim-konsum, kufizohet në [0,kapacitet]; konsumi i paplotësuar quhet mungesë dhe teprica që nuk ruhet humbje. Mortality është opsionale në bibliotekë (default 0), në CLI default 0.01 për ditë mungese. Popullsia fraksionale e brendshme ndjek P_new=P_old*exp(-mortality*deficitDays), ku deficitDays është maksimumi ndër burimet esenciale i mungesës/konsumit ditor. Raportimi i popullsisë është i plotë; pjesa fraksionale mbahet që ndarja e intervaleve të mos prodhojë vdekje artificiale. Normat e konsumit nuk shkallëzohen automatikisht pas humbjes së popullsisë.

Survival nuk është ndjekje e një kohorte fillestare: ngjarjet mund të shtojnë koloni ose të ndryshojnë regjistrimin e popullsisë. Ndryshimet e censusit nuk regjistrohen automatikisht si vdekje nga mungesa. Humbjet direkte STOCK_CHANGE janë ndryshime të jashtme të stokut; nuk numërohen si waste operative.

## Pasiguria

`--stochastic` aktivizon dështimet me farë të riprodhueshme dhe kohën e ndryshueshme brenda intervalit të harkut. Përzierja e dy intervaleve ruan kohën e pritur të deklaruar. `--robust` planifikon sipas maksimumit të kohës; kjo garanton afatin vetëm nëse rruga/gjendja nuk ndryshon dhe kufijtë e deklaruar respektohen. Dështimet mbeten të mundshme. Rreziku është metrikë e veçantë nga besueshmëria probabilistike.


# Rezultatet eksperimentale

Këto janë matje reale të programit C++ në Linux, GCC 14.2.0, build Release (-O2 në CLI). Nuk janë ekzekutime në Windows. 66 ekzekutime krahasuese dhe 6 stress tests: 72 gjithsej. Testet funksionale janë veçmas: 38/38 grupe kaluan me Python të disponueshëm.

## Protokolli

Të gjitha metodat e shkallëzimit përdorin të njëjtën hyrje/farë dhe buxhet 10 000 ms / 1024 MiB për proces. Small/Medium/Large kanë fara 1,2,3; Extreme ka vetëm farën 1 (pilot). Ablation pa pruning ka një farë për madhësi. Garbage/cache/OS load nuk izolohen; rendi i metodave nuk u randomizua, prandaj diferencat e vogla kohore nuk provojnë epërsi. Koha wall përfshin procesin, ndërsa koha JSON përfundon përpara mbylljes së daljes. Të dhënat hyrëse dhe binari kanë SHA-256; shiko environment.json dhe dataset-manifest.json. Gjeneruesi dhe komandat ruhen me projektin. Nuk është përdorur bibliotekë optimizimi.

Profili është graf i rrallë me lidhje lokale/ring dhe misione të përsëritura mes origjinave të afërta; nuk është përfaqësues i çdo galaktike. `--no-auto-supply` e mban krahasimin në misionet e deklaruara; demonstrimi i plotë teston furnizimin autonom. Horizon dhe tick janë identike për metodat e të njëjtit dataset.

## Shkallëzimi

Tabelat e plota: [measurements.md](results/experiments/measurements.md), [CSV](results/experiments/measurements.csv). Grafikat:

![Shkallëzimi](results/experiments/scalability.png)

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

![Riparimi](results/experiments/replanning.png)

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


## Kontrolli përfundimtar

Harta e 18 kërkesave dhe kufizimet janë te [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md). Verifikimi në Windows dhe çdo ndryshim i fundit i formatit/buxhetit të profesorit mbeten për t’u konfirmuar.
