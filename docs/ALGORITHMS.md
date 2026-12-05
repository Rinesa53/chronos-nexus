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

### Furnizimi parandalues

Për një kërkesë me mungesë të pambuluar `N>0`, kandidati dërgon `q≤N` me besueshmëri të kombinuar `ρ`, kosto operative `c` dhe rrezik të akumuluar `r`. Minimizojmë `4(1−qρ/N) + c/(1+c) + r/(1+r) + q(1−ρ)/N` ndër kandidatët e provuar. Termat përfaqësojnë mungesën e pritshme, transportin, rrezikun dhe sasinë e humbur në rast dështimi. Normalizimi mban koston dhe rrezikun në [0,1), ndërsa pesha 4 i jep përparësi furnizimit të besueshëm. Barazimet zgjidhen sipas mbërritjes dhe kostos së rrugës. Kapaciteti në mbërritje, rezerva e donatorit dhe stoku i rezervuar kufizojnë sasinë përpara krahasimit.

Kontrolluesi merr deri 100 politika në rotacion dhe u jep përparësi mungesave më të afërta brenda këtij grupi. Barazimet favorizojnë planetin me rëndësi më të madhe. Çdo dërgesë e pranuar rezervon stokun përpara politikës tjetër. Kur ndryshon konsumi ose gjendja e një planeti, kontrolluesi rishikon kërkesën e atij planeti. Kjo heuristikë mund të humbasë një kombinim global më të mirë ose një furnizim që do të kërkonte zhvendosje paraprake të anijes.

Para se të hulumtojë itineraret për furnizim, përzgjedhësi përdor një kufi optimist të numrit të segmenteve. Koha minimale e skajit, e pjesëtuar me shpejtësinë maksimale të anijeve kandidate, është kufi i poshtëm për kohëzgjatjen e çdo segmenti. Kufiri llogaritet me mbledhje në të njëjtën njësi si planifikuesi. Kërkimi mbrapsht nga destinacioni gjen origjinat brenda këtij numri segmentesh. Ai lejon edhe rrugët e mbyllura dhe shpërfill karburantin, kapacitetin e rrezikun, prandaj përjashton një origjinë vetëm kur as kjo rrugë optimiste nuk mund të arrijë në afat. Me segmente që kanë kufi zero ose kur kufiri i segmenteve arrin 32 ose përshkimi kalon 4 096 nyje, përdoret kërkimi i plotë. Për anije me gjendje të barabartë ripërdoret vetëm një kërkim i përfunduar pa rrugë, për të cilin nuk janë prerë etiketa dhe nuk ka mbaruar buxheti.

## Strukturat

Galaxy përdor `std::unordered_map<int,Planet>` dhe listë fqinjësie në unordered_map; gjetja e nyjës O(1) në mesatare, O(V) në rastin e keq të hash-it, skanimi i fqinjëve O(deg(v)). Dijkstra përdor një min-heap dhe një hartë për koston dhe harkun paraardhës të çdo nyje të arritur. Router-i i kufizuar ka etiketat me prind, cost/fuel/time/loss dhe frontier hash sipas nyjës. Rezervimet e rrugëve janë në një hartë hash me çelësin (from,to), ndërsa rezervimet e stokut përdorin (planet,resource). Lista e harqeve hyrëse kërkon O(V+E) hapësirë shtesë dhe përdoret nga furnizimi. Indeksi i varësive ruan drejtimet mision→varësi dhe varësi→misione. Ngjarjet përdorin heap me çelës (kohë,sekuencë), ID unike dhe token për të shpërfillur ngjarje të vjetra. DP mban O(B) vlera dhe O(FB) bajte rindërtimi.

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

Greedy ruan fizibilitetin e planit përmes validimit dhe rezervimeve pas çdo caktimi; nuk provon optimalitet. Pranimi i një plani në simulator kontrollohet përsëri. Ngarkimi bëhet një herë; riparimi në fluturim nuk shton ngarkesë/karburant. Ndryshimi i një nyje/harku gjen përdoruesit e tij përmes indeksit. Një përkeqësim i rrugës kufizohet te planet që e përdorin. Hapja, shtimi ose përmirësimi i një rruge mund të krijojë alternativa për plane të tjera dhe shkakton shqyrtim më të gjerë.

DP 0/1 përdor rekurrencën dp[b]=max(dp[b],dp[b-cost]+value) me b në zbritje: çdo projekt përdoret më së shumti një herë. Rindërtimi ndjek tabelën take. Optimaliteti vlen vetëm për vlerat additive dhe buxhetin e plotë, kur DP përfundon dhe nuk përdoret fallback. Efektet e ndërvepruara të projekteve verifikohen te ConstructionSimulator; plani i pavlefshëm riparohet greedy dhe humb provën e optimalitetit. Projekti mund të përfundojë pas horizontit: kostot/zgjedhja raportohen, por efekti ende nuk hyn në gjendjen finale.

## Kompleksiteti

V=nyje, E=harqe, M=misione, S=anije, F=projekte, B=buxhet i plotë infrastrukture, L=etiketa të krijuara, H=etiketa të mbajtura për nyje, C=çifte të provuara, Q=ngjarje, K=riplanifikime të prekura, R=burime për nyje. Kostot e mëposhtme janë algoritmike; bajtet e historikut/daljes shtohen veçmas.

| Komponenti | Rast i mirë | Mesatar (varet nga hyrja) | Rast i keq / kufi | Hapësira shtesë |
|---|---|---|---|---|
| Dijkstra | origin=destination: O(1) në mesatare | nën-grafi i arritur | O((V+E)log(V+E)) me hash mesatar dhe heap lazy | O(V+E) lazy heap |
| Router me etiketa | ndalim/rrugë direkte | varet nga frontier Pareto | pa kufij eksponencial; me kufij rreth O(L*Δ*(H+log L+log V)) | O(L+VH) |
| Greedy | pa misione/çifte | origjinat ulin C | O(M log M+S+C*(routeCost+pathValidation)+reservations) me hash mesatar. Pa kufi C≤M*S | O(M+S+E+rezervime+rrugë) |
| Hybrid | një kalim i mundur | deri 3 kalime | deri 3*greedy, buxhet/kandidat i përbashkët | disa plane dhe rezervime |
| Knapsack | F=0: O(1) pas validimit | O(FB) në modalitetin DP | O(FB); fallback O(F log F) | O(FB); fallback O(F) |
| Event heap | pa event: O(1) | O(log Q) për futje/heqje | O(Q log Q)+efektet | O(Q+historik) |
| Repair | varësi pa përdorues | K shumë më i vogël se M | O(K*routeCost)+indeksim/kopjim i gjendjes; broad K=M | indekset dhe staging |
| Burimet | bosh: O(1) | çdo hap skanon gjendjen | O(V + VR log(1+R)) me hash mesatar për timestamp | O(VR)+historik |
| Furnizimi parandalues | O(P) kur asnjë nga P politikat nuk parashikon mungesë | rendit P dhe provon donatorët me anije të lira vetëm për mungesat e parashikuara | O(P log P + P(S log S + M + V_a + E_a + C·A·T_rrugë)) me hash mesatar) | O(P + S + M + L + V_a) shtesë për ciklin |

Këtu P është madhësia e grupit të politikave, C anijet kandidate të kontrolluara për politikë, A kufiri i riparimeve të sasisë për kandidat plus një kërkim provues, V_a dhe E_a janë nyjet dhe harqet e shqyrtuara mbrapsht për një politikë, ndërsa T_rrugë përfshin kërkimin dhe validimin e itinerarit. Misionet ekzistuese validohen dhe angazhimet e furnizimit përmblidhen një herë për politikë. Çdo kandidat kontrollon suficitin e donatorit të vet dhe kufizimet e itinerarit. Në nisje, zbulimi i politikave skanon V nyjet për burimet esenciale. Pas ndryshimit të konsumit, rishikon burimet e nyjes së prekur.

Δ është shkalla maksimale dalëse; kontrolli i rrugës përdor skanim fqinjësh, prandaj mos e zëvendëso automatikisht pathValidation me O(gjatësi) në graf me shkallë të lartë. Map/set shtojnë faktorë logaritmikë. Për unordered_map, përplasjet patologjike të hash-it mund të shtojnë faktor O(V) te lookup-et e grafit/distancave; kufijtë e tabelës për Dijkstra supozojnë hash mesatar, jo garanci kundër hyrjes kundërshtare. Nuk ekziston një mesatare universale pa shpërndarje hyrjeje; mesataret empirike janë në EXPERIMENTS.md. Kufijtë kooperativë nuk e bëjnë kompleksitetin real O(1).

## NP-hard dhe kompromiset

Nënproblemi i infrastrukturës përmban 0/1 knapsack, prandaj problemi i përgjithshëm është NP-hard (knapsack është dobët NP-hard dhe DP pseudo-polinomial në B). Rrugët me disa kufizime burimesh dhe kombinimi i caktimit/orareve shtojnë vështirësi. Dijkstra nuk e zgjidh këtë problem të përgjithshëm. Strategjia praktike përdor zgjidhje të shpejta të vlefshme, dominim, kufij gjendjesh, buxhet të përbashkët dhe riparim lokal. Nuk jep certifikatë optimumi global.
