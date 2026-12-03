# Vendosja e hapave 17–20 në projektin ekzistues

Përditësimi është përgatitur mbi commit-in `3d41054` të repository-t Rinesa53/chronos-nexus. Të 30 skedarët ekzistues të testeve janë ruajtur; shtohen testet e reja. Ndryshimet janë ndarë në 16 grupe commit-esh në shqip. Gjendja përfundimtare është kontrolluar në Linux, jo në Windows. Commit-et e ndërmjetme kanë varësi dhe nuk pretendohet se ndërtohen të gjitha veçmas.

## 1. Importoje historinë e përditësimit

Shkarko `chronos-hapat-17-20.bundle` nga biseda dhe ruaje te Downloads. Në terminalin e projektit ekzistues (dosja që përmban CMakeLists.txt), ekzekuto:

```powershell
git status
git pull --ff-only "$env:USERPROFILE\Downloads\chronos-hapat-17-20.bundle" perfundo-hapat-17-20
```

Kjo importon commit-et lokalisht, pa kërkuar lidhje GitHub gjatë importimit. `--ff-only` ndalon nëse historia lokale ka devijuar; nuk rishkruan historinë. Nëse Git raporton ndryshime lokale që do të mbishkruhen, ruaji ato me commit dhe dërgo mesazhin e plotë. Mos përdor reset --hard ose force push.

Nëse e ruajte bundle-in në dosje tjetër, përdor shtegun real të tij në komandë. Mos kopjo tekstin `PS C:\...>` si pjesë të komandës.

## 2. Ndërto dhe kontrollo në Windows

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build_windows.ps1
```

Skripti përdor MSYS2 UCRT64 te C:\msys64\ucrt64\bin nëse është i instaluar. PATH ndryshon vetëm për procesin. Krijon build-final, ndërton me një proces, ekzekuton testet dhe demonstrimin. Me Python të disponueshëm priten 38 grupe, pa Python 37 grupe C++. Në fund duhet të shfaqet `NDERTIMI, TESTET DHE DEMONSTRIMI KALUAN`.

Nëse ka gabim, dërgo gjithë daljen përpara hapit tjetër. Rezultati i demonstrimit ruhet te results/demo-windows.json. Mos ndrysho matjet e Linux duke i paraqitur si matje nga Windows.

## 3. Dërgo në GitHub pas verifikimit

```powershell
git log --oneline -16
git status
git push origin main
```

Nëse shfaqet sërish HTTP 408, prova që funksionoi në këtë projekt ishte:

```powershell
git -c http.version=HTTP/1.1 push origin main
```

Asnjë push nuk është kryer nga përgatitja e kësaj pakete. Emrat/grupet e commit-eve gjenden te updates/COMMITS.md. Importimi me bundle i sjell commit-et ekzistuese: nuk ke nevojë t'i krijosh përsëri me dorë.

## Alternativa: kontrollo burimin veçmas

ZIP-i i burimit përmban versionin e plotë pa dosjen .git dhe pa binarë. Nxirre në një dosje tjetër, hape atë dosje dhe ekzekuto scripts/build_windows.ps1. Për projektin ekzistues prefero bundle-in: ruan historinë Git dhe ndalon kur ka konflikt historie.

## Çfarë mbetet para dorëzimit

Hapat 17–20 përfshijnë buxhetet, optimizuesin adaptiv/hibrid, score/statistikat, CLI/formatin hyrës, dataset-et, eksperimentet dhe raportin e plotë në README. Mbeten verifikimi Windows (hapi 21) dhe auditimi i udhëzimeve të fundit të profesorit, autorësia dhe prezantimi (hapi 22). Shiko docs/REQUIREMENTS.md dhe docs/PREZANTIMI.md. Kufizimi kohor është kooperativ, jo garanci hard real-time; ky kufi dhe statuset e ndërprerjes janë dokumentuar.
