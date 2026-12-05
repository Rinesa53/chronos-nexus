# Chronos Nexus

Chronos Nexus është një program në C++20 që planifikon dhe simulon furnizimin e një civilizimi ndëryjor. Për çdo mision zgjedh një anije, ngarkesën dhe rrugën. Gjithashtu vendos cilat objekte mund të ndërtohen me buxhetin në dispozicion dhe parashikon ku mund të mungojnë burimet.

Për shembull, nëse një koloni po harxhon ushqimin më shpejt se ç’e prodhon, programi llogarit kur do t’i mbarojë stoku dhe kërkon një dërgesë që mbërrin në kohë. Nëse një rrugë mbyllet, kontrollon cilat dërgesa e përdorin dhe përpiqet t’ua ndryshojë itinerarin.

## Si ta ekzekutosh

Në Windows, hape PowerShell në dosjen e projektit dhe ekzekuto komandën e mëposhtme.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_windows.ps1
```

Skripti ndërton projektin në `build-final`, ekzekuton testet dhe ruan rezultatin e demonstrimit te `results/demo-windows.json`. Për ndërtim duhen CMake dhe një kompilues me mbështetje për C++20. Nëse ke MSYS2 UCRT64 te `C:\msys64\ucrt64\bin`, skripti përdor GCC dhe Ninja. Python 3 duhet për testin e integrimit dhe eksperimentet.

Në Linux, ndërto projektin dhe ekzekuto testet me këto komanda.

```bash
cmake -S . -B build-final -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-final --parallel 2
ctest --test-dir build-final --output-on-failure
./build-final/chronos_nexus --input datasets/demo.cnx --output results/demo-local.json --time-ms 5000 --memory-mb 512
```

Programi merr një skedar tekstual **CNX v1** me vendndodhjet, rrugët, burimet, anijet, flotat, misionet, projektet e ndërtimit dhe ngjarjet. Dalja JSON tregon caktimet e anijeve, oraret, rrugët, sasitë e rezervuara, ndërtimet, mungesat e parashikuara dhe ndryshimet e planit. Në fund jep pikët dhe statistikat, përfshirë popullsinë, burimet e dorëzuara ose të humbura, misionet, distancën, karburantin, koston, rrezikun, gjendjet e shqyrtuara, riplanifikimet, kohën dhe memorien. [Formati CNX dhe JSON](docs/INPUT_OUTPUT.md) · [Hyrja e demonstrimit](datasets/demo.cnx)

## Modeli i problemit

Në çdo kohë `t`, galaktika është një graf i drejtuar `G(t) = (V(t), E(t))`. Një nyje përfaqëson një planet, koloni ose stacion. Ajo ruan koordinatat, popullsinë, nivelin teknologjik, mbrojtjen, rëndësinë strategjike dhe të dhënat për stokun, prodhimin, konsumin dhe magazinimin. Një hark përfaqëson një rrugë të zakonshme ose një vrimë krimbi. Ai ka distancë, kohë udhëtimi dhe intervalin e saj, kosto karburanti, rrezik, kapacitet, besueshmëri dhe gjendje hapur ose mbyllur.

Për një mision përzgjidhen anija, koha e nisjes dhe itinerari. Një anije duhet të jetë e lirë në origjinë, të ketë aftësitë e kërkuara dhe të mbajë ngarkesën brenda kapacitetit të saj. Misioni duhet të mbërrijë deri në afat. Itinerari duhet të ketë karburant të mjaftueshëm, të kalojë nga harqe të hapura me kapacitet të lirë dhe të plotësojë besueshmërinë minimale. Stoku dhe hapësira në rrugë rezervohen që dy misione të mos përdorin të njëjtin kapacitet.

Për ndërtimin, `y_j = 1` kur zgjidhet projekti `j` dhe `0` kur lihet jashtë. Me kosto `b_j` dhe buxhet `B`, duhet të vlejë `Σ(b_j × y_j) ≤ B`. Efektet mbi prodhimin, popullsinë, energjinë ose zhvillimin zbatohen kur objekti përfundon.

### Të dhënat që e bëjnë planin të përditësueshëm

Grafi ka lista të fqinjëve dalës dhe hyrës. Tabelat hash gjejnë nyjet sipas ID-së, stokun e rezervuar sipas `(planet, burim)` dhe kapacitetin e rezervuar sipas `(origjinë, destinacion)`. Dy indekse lidhin çdo mision me elementet që përdor dhe çdo element me misionet që varen prej tij. Një radhë me përparësi nxjerr ngjarjet sipas kohës dhe rendit të regjistrimit.

## Algoritmet

### Rrugëzimi dhe pasiguria

Çdo mision mund të caktojë pesha të ndryshme për distancën, karburantin, kohën dhe rrezikun. Kostoja e rrugës është shuma e kostove të harqeve (`w_d × distancë + w_f × karburant + w_t × kohë + w_r × rrezik`). Koha përshtatet sipas shpejtësisë së anijes. Besueshmëria e kombinuar është besueshmëria e anijes shumëzuar me besueshmërinë e secilit hark. Ky model merr si të pavarura dështimet.

Modaliteti adaptiv provon fillimisht **Dijkstra**. Me pesha jonegative, Dijkstra jep rrugën me koston më të vogël kur kërkimi përfundon. Pastaj kontrollohen kufizimet e misionit. Nëse itinerari i gjetur nuk mund të përdoret, kërkimi me etiketa **Pareto** mban disa mënyra për të arritur të njëjtën nyje. Çdo etiketë ruan koston, karburantin, kohën dhe humbjen e besueshmërisë `Σ(−log ρ_e)`, ku `ρ_e` është besueshmëria e një harku.

Në të njëjtën nyje hiqet një etiketë nëse një tjetër është të paktën po aq e mirë në të katër matjet. Çdo vazhdim i përbashkët ruan këtë renditje, prandaj heqja është e sigurt për kërkesën e dhënë. Kufijtë e numrit të etiketave dhe gjendjeve e shkurtojnë më tej kërkimin, por mund të lënë jashtë një rrugë të vlefshme. Programi raporton kur kërkimi është kufizuar.

Normalisht rruga planifikohet sipas kohës së pritshme. Me `--robust` përdoret koha më e gjatë e deklaruar në çdo hark. Me `--stochastic --seed 1` simulohen kohë të ndryshueshme dhe dështime që mund të riprodhohen me të njëjtën farë. Afati mbetet i mbrojtur nga luhatjet e kohës në modalitetin robust për aq kohë sa rruga nuk ndryshon dhe kohët reale qëndrojnë brenda intervaleve të dhëna.

### Planifikimi i misioneve dhe ndërtimeve

Planifikuesi **greedy** rendit misionet sipas prioritetit, rëndësisë, afatit dhe ID-së. Për secilin provon anijet e lira në origjinë. Kur pranon një caktim, rezervon anijen, stokun dhe kapacitetin e rrugës. Simulatori i kontrollon përsëri para zbatimit. Misionet pa caktim mund të presin dhe të shqyrtohen përsëri.

Planifikuesi **hibrid** provon deri në tri renditje. E para përdor prioritetin, e dyta favorizon ngarkesat më të vogla dhe e treta favorizon vlerën më të lartë për njësi ngarkese. Ai zgjedh planin me shumën më të madhe të vlerave të misioneve dhe përdor koston për të zgjidhur barazimet. Modaliteti `adaptive-meta` zgjedh hibridin kur ka deri në 16 misione, deri në 16 anije dhe të paktën 10 ms në dispozicion. Për rastet e tjera përdor greedy. Zgjedhja e një renditjeje mund të ndryshojë edhe mundësitë e cikleve pasuese të simulimit.

Për ndërtimet përdoret **programimi dinamik 0/1 knapsack**. Me vlerë `v_j` për projektin `j`, përditësimi është `dp[b] = max(dp[b], dp[b − b_j] + v_j)`. Buxhetet përshkohen në rend zbritës që projekti të merret vetëm një herë. Kur vlerat mund të mblidhen, tabela jep zgjedhjen optimale për këtë model. Nëse tabela është tepër e madhe ose buxheti i llogaritjes mbaron, përdoret një përzgjedhje greedy. Simulatori kontrollon efektet e projekteve dhe riparon përzgjedhjen kur ato bien në konflikt.

### Parashikimi dhe furnizimi

Midis ngjarjeve prodhimi dhe konsumi merren si të pandryshueshëm. Për shembull, me stok 10 000, konsum 700 dhe prodhim 300 njësi në ditë, stoku bie me 400 njësi në ditë dhe mbaron pas 25 ditësh. Programi kërkon një dërgesë para kësaj kohe, duke marrë parasysh dërgesat e planifikuara, stokun që duhet t’i mbetet donatorit dhe hapësirën në magazinën pritëse. Teprica mbi kapacitet llogaritet si humbje. Mungesa e burimeve esenciale mund të ulë popullsinë.

Për një mungesë të pambuluar `N`, një dërgesë me sasi `q`, besueshmëri `ρ`, kosto `c` dhe rrezik `r` vlerësohet me formulën e mëposhtme. Kandidati me vlerën më të ulët ka përparësi.

```text
4 × (1 − qρ/N) + c/(1 + c) + r/(1 + r) + q(1 − ρ)/N
```

Pesha 4 favorizon dërgesat që pritet ta mbulojnë mungesën. Termat e tjerë llogarisin transportin, rrezikun dhe sasinë që humbet nëse dërgesa dështon. Kontrolluesi shqyrton deri në 100 politika për cikël në rotacion dhe brenda atij grupi nis me mungesat më të afërta.

Një optimizim i projektit është **filtrimi i origjinave sipas afatit**. Para kërkimit të itinerareve, programi përshkon grafikun mbrapsht nga destinacioni. Numri i segmenteve që mund të përshkohen deri në afat vlerësohet duke përdorur segmentin më të shpejtë dhe anijen më të shpejtë kandidate. Kjo jep një kufi optimist. Nëse as me këtë kufi një origjinë nuk arrihet në kohë, ajo përjashtohet. Origjinat e mbetura kalojnë kontrollet e plota. Kur kufiri nuk i shërben kërkimit, programi shqyrton listën e plotë. [Korrektësia dhe kufijtë e metodës](docs/ALGORITHMS.md#furnizimi-parandalues)

### Riplanifikimi pas ngjarjeve

Kur mbyllet një rrugë ose prishet një anije, indeksi gjen caktimet që varen prej saj. Për anijet që presin nisjen, programi mund të lirojë rezervimet dhe ta planifikojë misionin përsëri. Për një anije në fluturim, pjesa e mbetur e rrugës rishikohet në nyjën e radhës me ngarkesën dhe karburantin që ka anija. Planet që vazhdojnë të jenë të vlefshme ruhen. Hapja ose përmirësimi i një rruge mund të kërkojë një shqyrtim më të gjerë, sepse krijon mundësi edhe për misionet që s’e përdornin atë.

```text
Gjej rrugën(anija, misioni)
    Provo Dijkstra në modalitetin adaptiv
    Nëse rruga plotëson kufizimet, ktheje
    Zgjero etiketën me koston më të ulët përmes harqeve të hapura
    Hiq etiketat e pavlefshme ose të dominuara
    Vazhdo deri te zgjidhja, shterimi i mundësive ose kufiri i kërkimit

Planifiko(misionet, anijet)
    Rendit misionet dhe grupo anijet sipas vendndodhjes
    Për çdo mision, provo anijet e përshtatshme dhe rezervo caktimin e zgjedhur
    Në modalitetin hibrid, provo renditje të tjera brenda buxhetit
    Kthe planin e zgjedhur

Simulo(horizonti)
    Planifiko ndërtimet me buxhetin në dispozicion
    Deri në horizont ose në kufirin e buxhetit
        Përditëso stokun dhe popullsinë deri në hapin e radhës
        Zbato ngjarjet dhe përfundimet e ndërtimeve
        Gjej dhe riparo caktimet e prekura
        Parashiko mungesat dhe cakto misionet në pritje
```

## Si llogariten pikët

Çdo faktor normalizohet nga 0 në 1. Për shembull, suksesi i misioneve është vlera e misioneve të përfunduara si pjesë e vlerës së të gjitha misioneve. Mbulimi `coverage` është pjesa e horizontit të simuluar, me vlerë 1 kur arrihet fundi. Formula përmbledh përfitimet, humbjet dhe pjesën e simuluar.

```text
benefits  = 35*survival + 25*security + 10*growth + 10*science
            + 5*expansion + 15*missionSuccess
penalties = 30*shortage + 10*waste + 5*transport + 3*fuel
            + 5*risk + 2*energy + 20*failures + 5*compute
score     = benefits*coverage - penalties - 20*(1 - coverage)
```

Mbijetesa dhe siguria e furnizimit marrin peshat më të larta sepse ndikojnë drejtpërdrejt në gjendjen e kolonive. Mungesat dhe dështimet kanë penalitete të larta që një plan i lirë, por me pasoja të mëdha, të marrë më pak pikë. Transporti, karburanti, rreziku dhe llogaritja ndikojnë kur krahasohen plane me përfitime të ngjashme. Këto pesha janë zgjedhur për modelin e projektit. [Përkufizimet e faktorëve dhe supozimet](docs/SCORE.md)

## Kompleksiteti

Në tabelë, `V` dhe `E` janë nyjet dhe harqet, `M` misionet, `S` anijet, `F` projektet, `B` buxheti i ndërtimit, `C` çiftet anije–mision të provuara dhe `K` misionet e rishikuara. Për kërkimin me etiketa, `L` është numri i etiketave të përdorura, `H` kufiri për nyje dhe `Δ` numri maksimal i harqeve dalëse nga një nyje. `T_rrugë` përfshin kërkimin dhe validimin e një itinerari.

| Metoda | Rasti më i mirë | Sjellja në praktikë | Rasti më i keq | Hapësira shtesë |
|---|---|---|---|---|
| Dijkstra | `O(1)` kur nisja dhe mbërritja janë në të njëjtën nyje, me kërkim hash mesatar | Varet nga pjesa e grafit e vizituar | `O((V+E) log(V+E))` me hash mesatar | `O(V+E)` |
| Kërkimi me etiketa | Ndalim i hershëm | Varet nga numri i etiketave që nuk dominohen | Eksponencial pa kufij. Me kufij, rreth `O(LΔ(H+log L+log V))` | `O(L+VH)` |
| Planifikimi greedy | Pak ose asnjë çift për t’u provuar | Grupimi sipas origjinës ul `C` | `O(M log M + S + C·T_rrugë)`, plus rezervimet. Pa kufij, `C ≤ M·S` | Misionet, anijet, itineraret dhe rezervimet |
| Hibridi | Një kalim kur koha është e kufizuar | Deri në tri renditje | Deri në tri kalime greedy | Disa plane dhe rezervimet e tyre |
| Ndërtimi me knapsack | `O(1)` kur s’ka projekte, pas validimit | `O(FB)` kur përdoret tabela | `O(FB)` për tabelën ose `O(F log F)` për zgjedhjen greedy | `O(FB)` për rindërtim ose `O(F)` me greedy |
| Riplanifikimi | Kontroll i indeksit kur s’ka misione të prekura | Kur ngjarja është lokale, `K` mund të jetë shumë më i vogël se `M` | `O(K·T_rrugë)`, plus indeksimi dhe përgatitja e gjendjes. `K` mund të arrijë `M` | Indeksi i varësive dhe gjendja e ndërmjetme |

Mesatarja varet nga shpërndarja e hyrjeve. Formulat me hash mesatar mund të përkeqësohen nëse shumë çelësa përplasen. Radhitja e `Q` ngjarjeve kushton `O(Q log Q)`, pa përfshirë zbatimin e efekteve. Për furnizimin, çdo kërkim mbrapsht kushton `O(V_a + E_a)` në pjesën e grafit që viziton dhe ul numrin e kërkimeve të plota për donatorët. [Analiza e plotë](docs/ALGORITHMS.md#kompleksiteti)

Përzgjedhja e ndërtimeve me buxhet të kufizuar përmban problemin 0/1 knapsack dhe është NP-hard. Programimi dinamik është pseudo-polinomial sepse varet nga vlera numerike e `B`. Te rrugëzimi, kufizimet mbi kohën, karburantin dhe besueshmërinë mund të kërkojnë shumë etiketa për të njëjtën nyje. Filtrimi, dominimi dhe kufijtë e kërkimit e mbajnë punën brenda mundësive të programit. Kur përdoren kufij ose zgjedhje heuristike, plani i kthyer mund të jetë më i dobët se zgjidhja optimale.

## Eksperimentet

### Si u matën

Krahasimet përdorën të njëjtat hyrje për secilën metodë. Hyrjet gjenerohen me fara të përcaktuara dhe verifikohen me SHA-256. Për shkallëzimin, çdo proces pati buxhet 10 000 ms dhe 1 024 MiB. Koha matet nga nisja e procesit deri pas shkrimit të daljes. Matjet në Linux dhe Windows janë regjistruar veçmas. [Protokolli dhe matjet](docs/EXPERIMENTS.md)

| Dataset | Planetë | Rrugë | Misione |
|---|---:|---:|---:|
| Small | 100 | 500 | 50 |
| Medium | 1 000 | 10 000 | 500 |
| Large | 10 000 | 100 000 | 5 000 |
| Extreme | 100 000 | 1 000 000 | 50 000 |

Për ta përsëritur serinë në Windows, përdor këto komanda pas ndërtimit me MSYS2.

```powershell
python scripts/benchmark.py --binary build-final/chronos_nexus.exe --output build-final/audit-windows/experiments --datasets build-final/audit-windows/datasets --seeds 1 2 3 --extreme-repeats 3 --transient-datasets
python scripts/stress_benchmark.py --binary build-final/chronos_nexus.exe --output build-final/audit-windows/stress
python scripts/plot_results.py --results build-final/audit-windows/experiments
```

Skripti i shkallëzimit krahason metodat me JSON të përmbledhur dhe furnizimin automatik të çaktivizuar. Matplotlib nevojitet për grafikët.

### Çfarë treguan provat

- **Testet dhe demonstrimi në Windows.** Kaluan 38 nga 38 teste. Demonstrimi simuloi 12 ditë, përfundoi 8 misione, pati 0 dështime dhe zbatoi 13 ngjarje. Dalja JSON u validua. [Provat](results/verification/windows-audit.json)
- **Shkallëzimi para optimizimit në Windows.** Arritën horizontin 16 nga 16 prova Small, 16 nga 16 Medium dhe 15 nga 16 Large. Të 16 provat Extreme u ndalën gjatë leximit. [Seria e matjeve](docs/EXPERIMENTS.md#auditimi-në-windows)
- **Hibridi.** Në një skenar me stok 10 dhe misione me ngarkesat 10, 5 dhe 5, një kalim përfundoi një mision dhe dy kalime përfunduan dy. Kalimi i tretë shqyrtoi edhe 10 gjendje dhe përfundoi po aq misione. Në provën Extreme në Linux, `adaptive-meta` përfundoi 45 574 misione në 4,75 s, ndërsa `adaptive-hybrid` përfundoi 39 962 në 8,81 s. Kjo provë përdori një farë, daljen e përmbledhur dhe furnizimin automatik të çaktivizuar. [Krahasimet me greedy, Dijkstra dhe kërkimin me etiketa](results/experiments/measurements.md)
- **Riplanifikimi.** Pas mbylljes së një rruge, metoda inkrementale rishikoi 1 mision dhe riplanifikimi i gjerë rishikoi 100. Të dyja përfunduan 100 misione. Mesatarja në tri prova në Windows ishte 0,265 ms dhe 28,928 ms përkatësisht për riparimet. [Matjet](docs/EXPERIMENTS.md#auditimi-në-windows)
- **Kufizimi i kërkimit.** Në grafin me 18 shtresa, kërkimi me kufi të ulët etiketash arriti horizontin pasi shqyrtoi 673 gjendje. Dy konfigurimet me më shumë etiketa u ndërprenë nga buxheti prej 500 ms. Ky skenar mat punën e kërkimit dhe përdor një horizont më të shkurtër se fluturimi. [Provat e stresit](docs/EXPERIMENTS.md#auditimi-në-windows)
- **Pasiguria.** Në tri provat stokastike, politikat me kohë të pritshme dhe me kohë maksimale përfunduan nga katër misione për farë, pa dështime të vërejtura. Ky kampion i vogël jep një kontroll të sjelljes së programit. [Provat e pasigurisë](docs/EXPERIMENTS.md#auditimi-në-windows)

Grafiku i shkallëzimit paraqet krahasimin historik në Linux. Grafiku i dytë përdor matjet e riplanifikimit në Windows.

![Koha sipas madhësisë së dataset-it dhe metodës në Linux](results/experiments/scalability.png)

![Koha e riparimit inkremental dhe e riplanifikimit të gjerë në Windows](results/verification/windows-replanning.png)

### Extreme në Windows pas optimizimit

Matja fillestare tregoi se pengesa kryesore ishte leximi i CNX. Në një provë diagnostikuese me të njëjtën hyrje dhe me 120 s për secilin version, leximi dhe dekodimi ranë nga **66,843 s në 2,246 s**. Ndërtimi dhe validimi i grafit morën rreth 0,69 s në të dyja versionet. Puna tjetër u përqendrua te planifikimi i furnizimit, përditësimi i burimeve dhe shkrimi i JSON-it. [Matjet sipas fazës](docs/EXPERIMENTS.md#profilizimi-extreme-në-windows)

Matja e dorëzimit përdori versionin Release, **furnizim automatik dhe JSON të plotë**, me 10 s dhe 1 024 MiB për proces. Hyrja e parapërgatitur u dërgua përmes `stdin` dhe JSON-i u mor nga `stdout`. Në të tria provat programi arriti horizontin prej 10 ditësh dhe prodhoi JSON të vlefshëm.

| Fara | Koha e procesit | Misione të përfunduara | Gjendje të shqyrtuara | Memoria rezidente kulmore |
|---:|---:|---:|---:|---:|
| 1 | 6,237 s | 45 574 | 520 683 | 422,86 MiB |
| 2 | 8,878 s | 45 579 | 535 936 | 421,99 MiB |
| 3 | 7,208 s | 45 506 | 524 050 | 422,75 MiB |

Këto janë kohët e matura për tri hyrjet dhe mënyrën e ekzekutimit të përshkruar. [Arkivi i rezultateve Extreme](results/verification/windows-extreme-delivery.json)

## Kufizimet dhe përfundimi

Kufiri kohor kontrollohet gjatë punës dhe programi rezervon një pjesë të kohës për daljen. Në hyrje të tjera një operacion i gjatë ose shkrimi i JSON-it mund ta çojë procesin përtej afatit. Kur ndërpritet, dalja tregon statusin dhe pjesën e horizontit të arritur. Windows kufizon memorien e konfirmuar përmes Job Object, ndërsa Linux kufizon hapësirën e adresimit. Statistika e memories rezidente mat sa memorie fizike ka përdorur procesi në kulm.

Anijet ngarkohen aty ku ndodhen. Zhvendosja automatike e anijeve bosh, furnizimi me karburant gjatë udhëtimit dhe koordinimi i formacioneve të flotës mbeten zgjerime të mundshme. Parashikimi varet nga normat e deklaruara dhe mund të ndryshojë kur ndodh një ngjarje. Hyrjet e konkursit me format tjetër do të kërkojnë përshtatje të lexuesit.

Provat tregojnë ku përfitohet nga secila teknikë. Dijkstra zgjidh shpejt rrugët e thjeshta, etiketat trajtojnë kufizimet shtesë, ndërsa indeksi i varësive kursen riplanifikime pas një ndryshimi lokal. Hibridi ia vlen në disa grupe të vogla misionesh. Kur grafi ose numri i kombinimeve rritet shumë, kufijtë e kërkimit bëjnë dallimin në kohën dhe memorien e përdorur. [Auditimi i 18 kërkesave](docs/REQUIREMENTS.md)

## Autorja

**Rinesa Kurtaliqi**

[Kontributi teknik i dokumentuar](docs/REQUIREMENTS.md#kontributi-teknik-i-dokumentuar)

## Referenca për algoritmet

- Rrugët më të shkurtra me algoritmin e Dijkstra-s. [Princeton · Algorithms, 4th Edition](https://algs4.cs.princeton.edu/44sp/)
- Programimi dinamik për problemin 0/1 knapsack. [MIT OpenCourseWare · Introduction to Algorithms](https://ocw.mit.edu/courses/6-006-introduction-to-algorithms-fall-2011/resources/recitation-21-dynamic-programming-knapsack-problem/index.html)
