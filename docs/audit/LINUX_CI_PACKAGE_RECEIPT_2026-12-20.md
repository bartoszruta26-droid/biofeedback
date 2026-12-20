# Odbiór pakietów Linux z GitHub CI, 20 grudnia 2026

Commit `main`: `c7bfbc9f1bdfceae3db804a340290a47540d7f9a`. Zwykłe CI po scaleniu zakończyło się
wynikiem 5/5. Na x86-64 oraz na ARM64 przeszło po 52/52 zarejestrowane
testy w konfiguracji Release i po 52/52 w Debug.

| Pakiet | Artefakt GitHub Actions | SHA-256 ZIP-u GitHub (metadane) | Wygaśnięcie UTC |
| --- | --- | --- | --- |
| `biofeedback-linux-deb` | [17355436841](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50599190449/artifacts/17355436841) | `1d72ea8813f2e61cb0af1d2192739cdf29ef1f261a88e88db7186f216f4f008c` | `2027-01-03T08:08:00Z` |
| `biofeedback-linux-x86_64-ubuntu22.04` | [17355098679](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50599190449/artifacts/17355098679) | `9317a39146bc95fe1d5dc5d986d86a3d570b74d12fccf8925c5f8a0d3cd1d783` | `2027-01-03T08:08:02Z` |
| `biofeedback-raspberry-pi-arm64-trixie-deb` | [17355212125](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50599190466/artifacts/17355212125) | `f6c9abf014b4c8731462cfb55abfa06f67cf5b4e5a916cd9341f2d8361705ece` | `2027-01-03T08:09:19Z` |

- [Log x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50599190449/job/156130030877)
  potwierdza pakiet Debian o architekturze `amd64` oraz oddzielną paczkę przenośną.
- [Log Raspberry Pi](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50599190466/job/156130031010)
  potwierdza pakiet Debian Trixie o architekturze `arm64`.

Powyższe sumy dotyczą zewnętrznych ZIP-ów publikowanych jako artefakty CI,
nie samych plików `.deb`. Nie pobierano ponownie plików i nie wykonywano
instalacji na rzeczywistym urządzeniu. Udany przebieg nie jest wydaniem
produkcyjnym ani potwierdzeniem działania z czujnikiem. Dobór pakietu i
czynności instalacji opisuje [instrukcja Linux](../INSTALL_LINUX.md).

## Kontrola po scaleniu z 20 grudnia, godz. 15:00 (Warszawa)

Nowy `main`: `c2a870d1f1f81ca95f9b76622a7cde6dcde8509d`. Zwykłe CI tego
commitu: 4/4. [Log kompilacji x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50634914532/job/156241856548)
potwierdza po 52/52 testy w Release i Debug oraz wykonanie testu ponownej
deinstalacji na fikcyjnych danych po usunięciu przeszkody skrótu (1/1).

| Pakiet x86-64 | Artefakt GitHub Actions | SHA-256 ZIP-u GitHub (metadane) | Wygaśnięcie UTC |
| --- | --- | --- | --- |
| `biofeedback-linux-deb` | [17370340917](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50634914532/artifacts/17370340917) | `5806987c86df4f71a884a0f61f636368d96d8a2c4e5e3d3031d4ada77262cb8d` | `2027-01-03T14:15:35Z` |
| `biofeedback-linux-x86_64-ubuntu22.04` | [17369538190](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50634914532/artifacts/17369538190) | `3f8536955e35650bcc1424e5ea9051e9d8ca5526c6b82ee94db46639d1d149ad` | `2027-01-03T14:15:36Z` |

Pakiet `biofeedback_1.0.0_amd64.deb` jest przeznaczony dla x86-64,
nie dla Raspberry Pi ARM64. Dla tego commitu nie uruchomiono kompilacji
ARM64; wcześniejszy artefakt z pierwszej tabeli nadal należy do `c7bfbc9`.
Powyższe dowody pochodzą z metadanych i logów CI, nie z lokalnego
pobrania, instalacji, uruchomienia programu ani próby sprzętu.

## Kontrola po scaleniu z 20 grudnia, godz. 21:00 (Warszawa)

Nowy `main`: `3f9f584f3d3c1baea02e2ea82c7e872304c183d7`. Trzy przebiegi dla tej
rewizji zakończyły się powodzeniem. [Log kompilacji x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50673164212/job/156361625651)
potwierdza po 52/52 testy w Release i Debug oraz 4/4 izolowane próby
deinstalacji (ponowienie po przeszkodzie i dokładne potwierdzenie).

| Pakiet x86-64 | Artefakt GitHub Actions | SHA-256 ZIP-u GitHub (metadane) | Wygaśnięcie UTC |
| --- | --- | --- | --- |
| `biofeedback-linux-deb` | [17385572322](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50673164212/artifacts/17385572322) | `925403e895ea54b20a8fdddae07d004517f1927a3def261de2f901d31b5bbe98` | `2027-01-03T20:17:14Z` |
| `biofeedback-linux-x86_64-ubuntu22.04` | [17385672383](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50673164212/artifacts/17385672383) | `0c0984508a046c9aac5e96fce76a55dd0956bae409515a654249aa7784b4dca0` | `2027-01-03T20:17:16Z` |

Dla tej rewizji nie było przebiegu ARM64 ani WebUI. Pakiety z tej tabeli
nie są przeznaczone dla Raspberry Pi ARM64. Sumy są metadanymi zewnętrznych
ZIP-ów, nie sumami samych plików `.deb`. Nie weryfikowano ich przez lokalne
pobranie ani nie instalowano i nie uruchamiano programu na urządzeniu.
