# Biofeedback ARM64: odbiór testowego artefaktu PR #1695

To zapis konkretnej próby CI, nie rekomendacja instalacji i nie artefakt z obecnego `main`.

| Dowód | Wynik |
|---|---|
| Przebieg i zadanie | [50648335238 / 156283942528](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50648335238/job/156283942528), `raspberry-pi-trixie-arm64` |
| Gałąź PR | [#1695](https://github.com/bartoszruta26-droid/biofeedback/pull/1695), `2c6ec345192d8511998dbab68f4ab6ebc3357bdd` |
| Faktyczny checkout zadania | `73e563918faef2766085d1e301379641c80ff861` (próbne scalenie z `c2a870d1f1f81ca95f9b76622a7cde6dcde8509d`) |
| Testy CI | 52/52 Release i 52/52 Debug |
| Metadane pakietu w logu | `biofeedback`, wersja `1.0.0`, architektura `arm64` |
| Artefakt | [17374823524](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50648335238/artifacts/17374823524), plik wewnętrzny `biofeedback-raspberry-pi-arm64-trixie.deb` |
| SHA-256 zewnętrznego ZIP-a według GitHub | `5ebe1f09f88c86d9501758795b36b7deefb00867498e02f41e8579c72b41f7a4` |
| Wygaśnięcie według GitHub | 2027-01-03 16:20:32 UTC (17:20:32 w Warszawie) |

Log pokazuje też utworzenie wewnętrznego `SHA256SUMS` dla DEB. Jego wartości nie należy zastępować skrótem ZIP-a. Nie pobrano ani nie sprawdzono zawartości ZIP-a lokalnie. Nie testowano instalacji ani uruchomienia na Raspberry Pi.

[Przebieg po scaleniu do `main`](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50673164212), dla `3f9f584f3d3c1baea02e2ea82c7e872304c183d7`, uruchomił tylko zadanie `linux-qt5-desktop`. Nie potwierdza zbudowania ani sprawdzenia paczki ARM64 dla tej rewizji, mimo że PR #1695 jest już scalony. Do odbioru nowej paczki ARM64 potrzebny jest odrębny przebieg z logiem faktycznego checkoutu docelowej rewizji.
