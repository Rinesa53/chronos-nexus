# CNX v1 dhe dalja JSON

Parser-i ndodhet te Scenario.h. Çdo rekord është një rresht; tekstet shkruhen në thonjëza ASCII, numrat me pikë dhjetore. ID janë integer. Koha është në ditë; njësitë e distancës/karburantit/kostos janë konsistente brenda dataset-it, pa konvertim fizik automatik. Rrugët janë të drejtuara: për lidhje dykahëshe shkruhen dy ROUTE.

```text
CHRONOS_NEXUS 1
SIMULATION horizon decisionInterval infrastructureBudget
RESOURCE "name" importance essential01
PLANET id "name" kind x y population technology defense strategicImportance
STOCK planetId "resource" amount productionPerDay consumptionPerDay storageCapacity
ROUTE from to distance expectedTime fuel risk capacity reliability available01 wormhole01 minimumTime maximumTime
SHIP id "name" location cargoCapacity fuelCapacity currentFuel speed reliability availableAt operatingCost capabilityCount "capability"...
MISSION id origin destination "resource" amount deadline priority importance capabilityCount "capability"... [ROUTING weightDistance weightFuel weightTime weightRisk minimumReliability]
FACILITY id planet "name" type cost constructionTime value populationImpact energyImpact technologyImpact defenseImpact impactCount "resource" signedProductionImpact...
FLEET id "name" shipCount shipId...
SUPPLY policyId destination "resource" horizon safetyStock minimumReliability weightDistance weightFuel weightTime weightRisk robust01
EVENT id time "label" severity TYPE payload...
END
```

Planet kind: 0 planet, 1 colony, 2 station. Facility type: përdor vlerat enum 0..7 në Facility.h (shiko emrat aty para ndryshimit). Intervali kohor (0,0) nënkupton kohë fikse; ndryshe minimum≤expected≤maximum. CapabilityCount/impactCount/shipCount duhet të përputhen me fushat pas tyre. FLEET përfaqëson grupimin e anijeve; vendimet e fluturimit mbeten individuale.

Pjesa opsionale `ROUTING` vlen për `MISSION` dhe `NEW_MISSION`. Katër peshat janë jo negative dhe besueshmëria minimale është në [0,1] për produktin e besueshmërisë së anijes dhe harqeve. Pa këtë pjesë, një mision i deklaruar përdor peshat 1, 0, 0, 0 dhe pragun 0. Furnizimet parandaluese trashëgojnë peshat e politikës `SUPPLY`. Politika ruhet edhe gjatë riparimit dhe shfaqet te `resource_allocation_plan`.

Ngjarjet:

| TYPE | Payload |
|---|---|
| ROUTE_AVAILABILITY | from to available01 |
| WORMHOLE_COLLAPSE | from to |
| ROUTE_UPDATE, NEW_ROUTE | fushat e plota ROUTE pa fjalën ROUTE |
| STOCK_CHANGE | planet "resource" signedDelta |
| RATE_CHANGE | planet "resource" production consumption |
| PLANET_UPDATE, NEW_PLANET | fushat PLANET pa fjalën PLANET, pastaj resourceCount dhe për çdo burim: "name" stock production consumption capacity |
| NEW_MISSION | fushat MISSION pa fjalën MISSION |
| SHIP_BREAKDOWN, SHIP_DESTROYED, SHIP_REPAIRED | shipId |

Severity ruhet si metadata; madhësia fizike është në payload, nuk shumëzohet përsëri. Ngjarjet për nyje/rrugë të ardhshme validohen në çastin e zbatimit dhe gabimi ruhet në log. Parser-i refuzon dublimet e ID-ve/stokut, endpoint-e fillestare të pavlefshme, numra të pavlefshëm, fusha tepricë dhe mungesën e END. Për shembull të plotë, përdor datasets/demo.cnx pa e rishkruar me dorë.

## Opsionet dhe dalja

`chronos_nexus --help` jep të gjitha opsionet. `--input -` lexon stdin, `--output -` shkruan stdout. `--no-auto-supply` çaktivizon zbulimin automatik të politikave; politikat SUPPLY të deklaruara mbeten aktive. `--no-pruning` çaktivizon dominimin dhe grupimin sipas origjinës, por kufijtë e punës mbeten. `--full-replan` është ablation që kërkon riparim të të gjitha planeve.

Dalja `chronos-nexus-result-v1` përmban status, input_complete, horizon_reached, simulation_time, metadata dhe:

- civilization_plan: vendndodhjet/burimet/popullsia, anijet, misionet, flota dhe historiku.
- spacecraft_assignments, resource_allocation_plan, mission_schedule, route_selections.
- infrastructure_decisions dhe predicted_future_shortages.
- dynamic_replanning_decisions me ngjarjen, numrin e misioneve kandidate dhe vendimin për secilin mision të shqyrtuar. `repair_completed` tregon nëse u shqyrtuan të gjithë kandidatët. Veprimi `deferred_in_transit` shënon kërkesën për riparim te nyja tjetër. Rezultati i fluturimit ruhet te `execution_history`.
- civilization_score me faktorët dhe performance_statistics me matjet.

`--summary` heq listat e detajuara. Mjetet e vlerësimit duhet të kontrollojnë status dhe input_complete para se të lexojnë planin. Buxhet shumë i vogël për hyrjen jep raport minimal; nuk raportohet një plan i paekzistuar. Gabimet e përdorimit kthejnë exit code 2; përfundimi normal dhe ndalimi i deklaruar nga buxheti kthejnë 0, prandaj kontrollo edhe status-in.

`--hybrid-passes 1|2|3` kufizon kalimet e metodës hibride. Dalja raporton `hybrid_passes_limit` dhe sa kalime u provuan në ciklet e caktimit me `hybrid_passes_evaluated`.

Koha brenda JSON matet para përfundimit të serializimit. Benchmark-u mat `wall_ms` nga nisja e procesit deri në dalje dhe `wall_budget_met` përdor kufirin e kërkuar. `horizon_reached` tregon veçmas nëse simulimi përfundoi. Procesi mund të kthejë një rezultat të pjesshëm brenda buxhetit.
