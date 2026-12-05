# Demonstrimi dhe pyetjet e prezantimit

Për të dhënat e ekipit dhe deklarimin e ndihmës, përdor seksionin përkatës në README. Matjet e Linux-it dhe Windows-it kanë arkiva të veçanta. Trego platformën, konfigurimin dhe farën kur citon një rezultat. [Provat eksperimentale](EXPERIMENTS.md)

## Demonstrim 8–10 minuta

1. Shpjego problemin si bashkim rrugëzimi, caktimi, stoku dhe zhvillimi nën pasiguri. Trego graf dinamik dhe kufizime fizike.
2. Trego dosjet include/src/tests dhe shpjego pse përdoren katër teknika: Dijkstra, etiketa Pareto, greedy, knapsack DP.
3. Ekzekuto ndërtimin/testet; hap demo.cnx dhe trego eventin e mbylljes, koloninë e re dhe misionin emergjent.
4. Ekzekuto demonstrimin në CLI. Në JSON trego `spacecraft_assignments`, `mission_schedule`, `route_selections`, `predicted_future_shortages`, `dynamic_replanning_decisions`, `civilization_score` dhe `performance_statistics`.
5. Shpjego rezervimin e stokut/kapacitetit; çfarë ndodh kur një mision anulohet ose anija humbet.
6. Trego grafikat e shkallëzimit dhe profilin e ri për Extreme. Trego sa zgjati procesi nga nisja deri në mbylljen e JSON-it, a arriti horizontin dhe cilat konfigurime u provuan me furnizim automatik. [Verifikimi Extreme për dorëzim](EXPERIMENTS.md#verifikimi-extreme-për-dorëzim)
7. Trego eksperimentin 1 kundrejt 100 riplanifikimeve dhe shembullin diamond. Shpjego kompromisin e label cap.
8. Përfundo me kufizimet: greedy jo optimum, hibridi jo gjithmonë më i mirë, afati kooperativ, pasiguria dhe input-i i fshehtë.

## Pyetje që duhet t'i shpjegosh vetë

- Pse Dijkstra i vetëm mund të zgjedhë rrugë që shkel karburantin?
- Pse -log(reliability) e kthen produktin në kufi aditiv?
- Kur është e sigurt dominance pruning dhe kur label cap humb garanci?
- Pse DP knapsack është pseudo-polinomial dhe pjesa globale NP-hard?
- Pse një greedy me më shumë misione sot mund të ketë score më të dobët nesër?
- Cilat ngjarje prekin vetëm disa plane dhe cilat kërkojnë kontroll më të gjerë?
- Si ndryshon koha e planifikuar expected nga upper-bound?
- Çfarë mat peak RSS dhe pse ndryshon nga kufiri virtual i memories?
- Çfarë bën programi kur buxheti mbaron gjatë leximit të hyrjes?
- Cili është kontributi yt i modifikuar dhe çfarë ndihme ke përdorur?
