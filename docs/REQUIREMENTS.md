# Auditimi i kërkesave të detyrës

Bazë: teksti i ngarkuar “Chronos Nexus: Autonomous Interstellar Civilization Optimization”. Kjo është hartë provash, jo deklarim se një numër testesh provon çdo hyrje. Statusi i kodit dhe matjeve më poshtë është për paketën në Linux; verifikimi Windows dhe rregullat e fundit të profesorit janë ende për t'u konfirmuar.

| Nr. | Kërkesa | Implementimi / prova | Kufiri i deklaruar |
|---:|---|---|---|
| 1 | Graf i madh dinamik me pesha | Galaxy, Route; GraphTests; dataset Extreme 100k/1m | graf sparse në matjet e shkallëzimit |
| 2 | Planetë, koloni, stacione, anije, burime, misione, ngjarje | Planet.kind, Spacecraft, Mission, DynamicEvent, Scenario; Model/Scenario/PlanetEventTests | flota është grup anijesh, jo fizikë formacioni |
| 3 | Rrugëzim efikas | Dijkstra, ConstrainedRouter, adaptive fallback; Graph/ConstrainedRoutingTests | nuk garantohet optimum me kufij gjendjesh |
| 4 | Distancë, fuel, time, risk, reliability | RouteWeights dhe kufijtë e MissionEvaluator; RobustPlanningTests | peshat janë surrogate, besueshmëria kufizim; CLI kryesor përdor default distance=1, të tjerat=0; ndryshohen përmes SchedulerConfig në C++ ose politikave SUPPLY |
| 5 | Burime të kufizuara midis planetëve konkurrues | StockReservations, PreventiveSupplyPlanner, MissionScheduler; StockReservation/PreventiveSupplyTests | heuristic, jo min-cost-flow global |
| 6 | Caktim/anije/kapacitet/disponueshmëri/prioritet/afate | MissionScheduler, FlightPlanValidator, FlightSimulator; Scheduler/CapacityRouting/MissionTests | një mision aktiv për anije, pa empty reposition |
| 7 | Infrastrukturë nën buxhet | InfrastructureOptimizer DP dhe greedy; Infrastructure/ConstructionTests | optimum vetëm për knapsack aditiv të përfunduar |
| 8 | Ndryshime rrugësh/burimesh/anijesh/misionesh | EventApplier, DynamicEventSimulator; Dynamic/Ship/PlanetEventTests | ngjarja e pavlefshme raportohet në log |
| 9 | Zbulim i planeve të pavlefshme | PlanDependencyIndex dhe validator | ndryshimet që krijojnë alternativa të reja invalidim konservativ |
| 10 | Riparim i pjesëve të prekura | WaitingPlanRepairer, rerouteLoadedFlight; Automatic/InTransit/WaitingRepairTests | ka staging/kopjim indeksi; jo gjithë sistemi është inkremental |
| 11 | Parashikim dhe furnizim parandalues | ResourcePredictor, SupplySourceSelector, PreventiveSupplyCoordinator; Prediction/SupplySource/PreventiveCoordinatorTests | norma konstante, deri 100 politika/cikël; mungesat mund të mbeten |
| 12 | Pasiguri/dështime/kohë të ndryshueshme | UncertaintyModel, stochastic Flights, robust-time; Uncertainty/StochasticFlight/RobustPlanningTests | supozim pavarësie dhe intervale të njohura |
| 13 | Të paktën 3 teknika të ndryshme | Dijkstra + multiobjective labels + greedy + DP | core C++ pa solver të jashtëm |
| 14 | Algoritëm i projektuar/ndryshuar ndjeshëm | adaptive route constraint repair + hybrid tri-order + global budget/reservations | studenti duhet të shpjegojë kontributin dhe ndihmën e marrë sipas lëndës |
| 15 | Analizë kohore/hapësinore | raporti në README dhe docs/ALGORITHMS.md | mesatarja varet nga shpërndarja; hash worst-case veçmas |
| 16 | Dataset-e me madhësi në rritje | 100/500/50; 1k/10k/500; 10k/100k/5k; 100k/1m/50k | Extreme një farë pilot, jo konkluzion statistikor |
| 17 | Pruning/heuristika/reduktim | dominance, label cap, origin grouping, candidate limits, greedy fallback | mund të humbasë rrugë fizibile/optimum |
| 18 | Buxhet kohor/memorie | ExecutionBudget + OS ProcessMemoryLimit; Budget/InfrastructureBudget/CliIntegrationTests; 72 matje | memoria kufizohet nga OS; afati kohor kooperativ, JO hard real-time; hyrja mund të mos inicializohet kur buxheti tepër i vogël |

## Kërkesa të tjera të detyrës

- Të 10 familjet e daljeve: ResultWriter; `scripts/validate_result.py` i kontrollon në rezultatin e plotë.
- Të 19 statistikat e detyrës: performance_statistics; testi CLI dhe validator kontrollojnë praninë/numrat finitarë. Pruning percentage = pruned/(pruned+labelsCreated)*100; kjo është pjesë e kandidatëve të vëzhguar, jo përqindje e gjithë hapësirës teorike.
- Pikët për mbijetesë, siguri burimesh, ekonomi, shkencë, zgjerim dhe misione me penalitete: CivilizationScore; SCORE.md; koeficientët e arsyetuar në README.
- Të tetë llojet e objekteve të ndërtimit: FacilityType; efektet aktivizohen pas constructionTime.
- Ngjarjet e shembullit: bllokimi/piratët si route availability, wormhole collapse, destroy/breakdown/repair, mission emergjence, rate decrease, new planet/route, population update, stock change, dangerous route update.
- Sfidë shtesë meta-optimization: RoutingMode::Adaptive dhe SchedulingStrategy::Adaptive zgjedhin algoritmin sipas fizibilitetit, madhësisë dhe buxhetit.
- Sfidë shtesë hybrid: tri renditje greedy + constraint repair + dynamic repair; krahasimet përfshijnë raste ku ndihmon dhe raste ku humbet. Nuk ka pretendim përmirësimi universal apo provë convergence.
- Eksperimente: 66 krahasime +6 adversarial; dynamic local event 1 kundrejt 100 riplanifikime; pruning on/off; expected/robust; tabela/grafika/raw JSON/CSV/hashes. Skenarët diamond dokumentojnë sjelljen e keqe.
- Raporti teknik është i përfshirë në README, me formalizim, supozime, pseudokod, korrektësi, best/average/worst/space, NP-hard, optimizime, metodologji, matje, grafikë, kufizime dhe përfundime.

## Çfarë duhet bërë para dorëzimit

1. Ekzekuto scripts/build_windows.ps1 dhe ruaj daljen 37/37 C++ ose 38/38 me Python, plus demo-windows.json. Rezultatet e Linux nuk e zëvendësojnë këtë.
2. Plotëso autorin/ekipin, lëndën dhe udhëzimin për ndihmën e përdorur. Lexo/shpjego kodin dhe shembujt.
3. Krahaso me njoftimet e fundit të profesorit: format input/output, koeficientët Q/T/M/R dhe sa strikt është afati. Nëse kërkohet kufi absolut kohor për çdo hyrje, duhet wrapper mbikëqyrës ose dizajn checkpoint/anytime shtesë; nuk e pretendojmë të zgjidhur nga kontrollet kooperative.
4. Kontrollo git diff/log dhe bëj push pas testeve. Përgatit demonstrimin/prezantimin; shiko PREZANTIMI.md.
