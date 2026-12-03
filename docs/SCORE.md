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
