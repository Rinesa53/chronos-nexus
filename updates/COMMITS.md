# Grupet e ndryshimeve dhe emrat e commit-eve

Katër grupe për secilin hap 17–20. Commit-et janë përgatitur mbi versionin 3d41054; bundle-i i sjell në repository pa i krijuar përsëri. Këto janë grupe importimi të një përditësimi me varësi; gjendja përfundimtare është testuar, jo secili commit i ndërmjetëm. Skedarët e listuar zëvendësohen tërësisht; nuk nevojitet futje kodi në rreshta të caktuar. Importimi me Git --ff-only ruan historinë dhe ndalon kur ajo ka devijuar. Të 30 testet ekzistuese janë ruajtur pa ndryshim.

## 17-1

`Shto buxhetin e kohes dhe kufirin e memories`

Krijohen kontrolli i kohës, matjet e memories dhe kufiri nga OS; CMake ndërton programin dhe zbulon testet.

- `CMakeLists.txt`
- `include/ExecutionBudget.h`
- `include/ProcessMemoryLimit.h`

## 17-2

`Kufizo kerkimin e rrugeve dhe ruaj zgjidhjen fizibile`

Rrugëzimi mbështet buxhet të përbashkët, etiketa Pareto, status optimal/partial dhe adaptive constraint repair.

- `include/ConstrainedRouter.h`
- `include/Dijkstra.h`
- `include/MissionEvaluator.h`
- `src/Dijkstra.cpp`
- `tests/ExecutionBudgetTests.cpp`

## 17-3

`Shto planifikimin hibrid dhe zgjedhjen adaptive`

Tri renditje konkurruese me kufi të përbashkët kandidatësh; meta-shtresa zgjedh greedy ose hybrid.

- `include/MissionScheduler.h`
- `tests/HybridOptimizationTests.cpp`

## 17-4

`Integro kufijte e punes me simulimin dhe furnizimin`

Sinkronizohet modeli/simulatori ekzistues me rezervimet, kufijtë, matjet, popullsinë dhe zbulimin e politikave. Kopjohen versionet e plota; skedarët e pandryshuar nuk rishkruhen.

- `include/CivilizationSimulator.h`
- `include/ConstructionEffects.h`
- `include/ConstructionSimulator.h`
- `include/DynamicEvent.h`
- `include/DynamicEventSimulator.h`
- `include/EventApplier.h`
- `include/Facility.h`
- `include/FlightExecutionOptions.h`
- `include/FlightPlanValidator.h`
- `include/FlightSimulationTypes.h`
- `include/FlightSimulator.h`
- `include/Galaxy.h`
- `include/InfrastructureOptimizer.h`
- `include/Mission.h`
- `include/MissionCoordinator.h`
- `include/MissionCoordinatorTypes.h`
- `include/PlanDependencyIndex.h`
- `include/Planet.h`
- `include/PlanningTime.h`
- `include/PreventiveSupplyCoordinator.h`
- `include/PreventiveSupplyPlanner.h`
- `include/ResourcePredictor.h`
- `include/ResourceSimulationOptions.h`
- `include/ResourceSimulationTypes.h`
- `include/ResourceSimulator.h`
- `include/Route.h`
- `include/RouteReservations.h`
- `include/Spacecraft.h`
- `include/StockReservations.h`
- `include/SupplySourceSelector.h`
- `include/UncertaintyModel.h`
- `include/WaitingPlanRepairer.h`
- `src/Galaxy.cpp`
- `tests/AutomaticRepairTests.cpp`
- `tests/CapacityRoutingTests.cpp`
- `tests/CivilizationSimulationTests.cpp`
- `tests/ConstrainedRoutingTests.cpp`
- `tests/ConstructionTests.cpp`
- `tests/DynamicEventTests.cpp`
- `tests/FlightSimulationTests.cpp`
- `tests/GraphTests.cpp`
- `tests/InTransitRepairTests.cpp`
- `tests/InfrastructureBudgetTests.cpp`
- `tests/InfrastructureTests.cpp`
- `tests/MissionCoordinatorTests.cpp`
- `tests/MissionTests.cpp`
- `tests/ModelTests.cpp`
- `tests/PlanDependencyTests.cpp`
- `tests/PlanTrackingTests.cpp`
- `tests/PlanetEventTests.cpp`
- `tests/PredictionTests.cpp`
- `tests/PreventiveCoordinatorTests.cpp`
- `tests/PreventiveRoutingTests.cpp`
- `tests/PreventiveSupplyTests.cpp`
- `tests/ResourceSimulationTests.cpp`
- `tests/RobustPlanningTests.cpp`
- `tests/RoutingIntegrationTests.cpp`
- `tests/SchedulerTests.cpp`
- `tests/ShipEventTests.cpp`
- `tests/StochasticFlightTests.cpp`
- `tests/StockReservationTests.cpp`
- `tests/SupplySourceTests.cpp`
- `tests/UncertaintyTests.cpp`
- `tests/WaitingRepairTests.cpp`

## 18-1

`Percakto piket e civilizimit dhe testet e mbijeteses`

Shto funksionin objektiv me faktorë dhe penalitete eksplicite, plus kontrollet e mbijetesës dhe ndarjes së intervaleve.

- `include/CivilizationScore.h`
- `tests/CivilizationScoreTests.cpp`

## 18-2

`Raporto matjet reale te simulimit`

Bashko statistikat e burimeve, energjisë dhe kërkimit nga ekzekutimi real.

- `include/SimulationMetrics.h`
- `tests/SimulationMetricsTests.cpp`

## 18-3

`Shto serializimin e sigurt JSON`

Shkrues streaming, escaping dhe kontrolle për numrat e pavlefshëm.

- `include/JsonWriter.h`
- `tests/JsonWriterTests.cpp`

## 18-4

`Dokumento objektivin dhe analizen e algoritmeve`

Formalizim, pseudokod, korrektësi, NP-hard, best/average/worst/space dhe arsyetimi i peshave.

- `docs/ALGORITHMS.md`
- `docs/SCORE.md`

## 19-1

`Lexo skenaret CNX dhe valido hyrjen`

Parser për galaktikën, burimet, flotat, projektet dhe të gjitha ngjarjet e modeluara.

- `include/Scenario.h`
- `tests/ScenarioTests.cpp`

## 19-2

`Lidh programin CLI me daljet dhe testin e integrimit`

Programi i ekzekutueshëm merr skenar/parametra dhe prodhon familjet e kërkuara të rezultateve; kontrollohen buxheti dhe hyrjet e gabuara.

- `include/ResultWriter.h`
- `scripts/cli_integration.py`
- `scripts/validate_result.py`
- `src/main.cpp`

## 19-3

`Gjenero datasetet dhe skenarin demonstrues`

Katër përmasat e detyrës, fara të riprodhueshme dhe demonstrim me ngjarje dinamike.

- `datasets/demo.cnx`
- `datasets/small-seed1.cnx`
- `scripts/generate_datasets.py`

## 19-4

`Shto ndertimin ne Windows dhe udhezimet e formatit`

Komandat ruhen në skedar PowerShell për të shmangur gabimet nga kopjimi; programi ndërtohet/testohet para demonstrimit.

- `docs/INPUT_OUTPUT.md`
- `scripts/build_windows.ps1`

## 20-1

`Shto krahasimet eksperimentale dhe skenaret stress`

Harness për metodat, pruning, riparimin, pasigurinë dhe grafet adversariale.

- `scripts/benchmark.py`
- `scripts/plot_results.py`
- `scripts/stress_benchmark.py`

## 20-2

`Ruaj rezultatet reale dhe provat e verifikimit`

72 matje, JSON/CSV, farat/SHA-256, mjedisi dhe kalimi i 38 testeve në Linux.

- `results/demo-full.json`
- `results/experiments/dataset-manifest.json`
- `results/experiments/environment.json`
- `results/experiments/extreme-1-adaptive-greedy.json`
- `results/experiments/extreme-1-adaptive-hybrid.json`
- `results/experiments/extreme-1-adaptive-meta.json`
- `results/experiments/extreme-1-constrained-greedy.json`
- `results/experiments/extreme-1-dijkstra-greedy.json`
- `results/experiments/extreme-1-hybrid-no-pruning.json`
- `results/experiments/large-1-adaptive-greedy.json`
- `results/experiments/large-1-adaptive-hybrid.json`
- `results/experiments/large-1-adaptive-meta.json`
- `results/experiments/large-1-constrained-greedy.json`
- `results/experiments/large-1-dijkstra-greedy.json`
- `results/experiments/large-1-hybrid-no-pruning.json`
- `results/experiments/large-2-adaptive-greedy.json`
- `results/experiments/large-2-adaptive-hybrid.json`
- `results/experiments/large-2-adaptive-meta.json`
- `results/experiments/large-2-constrained-greedy.json`
- `results/experiments/large-2-dijkstra-greedy.json`
- `results/experiments/large-3-adaptive-greedy.json`
- `results/experiments/large-3-adaptive-hybrid.json`
- `results/experiments/large-3-adaptive-meta.json`
- `results/experiments/large-3-constrained-greedy.json`
- `results/experiments/large-3-dijkstra-greedy.json`
- `results/experiments/measurements.csv`
- `results/experiments/measurements.json`
- `results/experiments/medium-1-adaptive-greedy.json`
- `results/experiments/medium-1-adaptive-hybrid.json`
- `results/experiments/medium-1-adaptive-meta.json`
- `results/experiments/medium-1-constrained-greedy.json`
- `results/experiments/medium-1-dijkstra-greedy.json`
- `results/experiments/medium-1-hybrid-no-pruning.json`
- `results/experiments/medium-2-adaptive-greedy.json`
- `results/experiments/medium-2-adaptive-hybrid.json`
- `results/experiments/medium-2-adaptive-meta.json`
- `results/experiments/medium-2-constrained-greedy.json`
- `results/experiments/medium-2-dijkstra-greedy.json`
- `results/experiments/medium-3-adaptive-greedy.json`
- `results/experiments/medium-3-adaptive-hybrid.json`
- `results/experiments/medium-3-adaptive-meta.json`
- `results/experiments/medium-3-constrained-greedy.json`
- `results/experiments/medium-3-dijkstra-greedy.json`
- `results/experiments/replanning-1-broad-replan.json`
- `results/experiments/replanning-1-incremental.json`
- `results/experiments/replanning-2-broad-replan.json`
- `results/experiments/replanning-2-incremental.json`
- `results/experiments/replanning-3-broad-replan.json`
- `results/experiments/replanning-3-incremental.json`
- `results/experiments/small-1-adaptive-greedy.json`
- `results/experiments/small-1-adaptive-hybrid.json`
- `results/experiments/small-1-adaptive-meta.json`
- `results/experiments/small-1-constrained-greedy.json`
- `results/experiments/small-1-dijkstra-greedy.json`
- `results/experiments/small-1-hybrid-no-pruning.json`
- `results/experiments/small-2-adaptive-greedy.json`
- `results/experiments/small-2-adaptive-hybrid.json`
- `results/experiments/small-2-adaptive-meta.json`
- `results/experiments/small-2-constrained-greedy.json`
- `results/experiments/small-2-dijkstra-greedy.json`
- `results/experiments/small-3-adaptive-greedy.json`
- `results/experiments/small-3-adaptive-hybrid.json`
- `results/experiments/small-3-adaptive-meta.json`
- `results/experiments/small-3-constrained-greedy.json`
- `results/experiments/small-3-dijkstra-greedy.json`
- `results/experiments/stochastic-expected-1.json`
- `results/experiments/stochastic-expected-2.json`
- `results/experiments/stochastic-expected-3.json`
- `results/experiments/stochastic-robust-1.json`
- `results/experiments/stochastic-robust-2.json`
- `results/experiments/stochastic-robust-3.json`
- `results/small-smoke.json`
- `results/stress/12-bounded.json`
- `results/stress/12-wide-no-dominance.json`
- `results/stress/12-wide.json`
- `results/stress/18-bounded.json`
- `results/stress/18-wide-no-dominance.json`
- `results/stress/18-wide.json`
- `results/stress/diamonds-12.cnx`
- `results/stress/diamonds-18.cnx`
- `results/stress/environment.json`
- `results/stress/measurements.json`
- `results/verification/build-environment.json`
- `results/verification/ctest-linux.txt`
- `results/verification/results-validation.txt`

## 20-3

`Analizo rezultatet dhe shto grafikat`

Tabela, grafikë, krahasime dhe kufizime; raportohet edhe kur hibridi humbet.

- `docs/EXPERIMENTS.md`
- `results/experiments/measurements.md`
- `results/experiments/replanning.png`
- `results/experiments/replanning.svg`
- `results/experiments/scalability.png`
- `results/experiments/scalability.svg`

## 20-4

`Perfundo raportin dhe auditimin e kerkesave`

README me raport të plotë, harta e 18 kërkesave, udhëzimi i importit dhe përgatitja e prezantimit.

- `.gitignore`
- `FILLIMI.md`
- `README.md`
- `docs/PREZANTIMI.md`
- `docs/REQUIREMENTS.md`
- `updates/COMMITS.md`

