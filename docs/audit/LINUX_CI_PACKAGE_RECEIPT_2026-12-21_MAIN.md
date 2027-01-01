# Odbiór pakietów Linux z main — 21 grudnia 2026

Źródło: `2dc8122a63d91d752ceb02cabb7c41e3304ad57c`, zdarzenie `push`
na `main`. [GitHub Actions — Linux desktop GUI build](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50757062223),
zadanie `linux-qt5-desktop` zakończone poprawnie w Ubuntu 22.04 x86-64.
Log zapisu `git log -1 --format=%H` potwierdza dokładnie powyższy SHA.

- Release: 52/52 testów; Debug: 52/52 testów.
- Kontrola istnienia programu i rozwiązywalności bibliotek przeszła.
  CI sprawdziło zawartość DEB (`amd64`, program, skrót i ikona).
- Po utworzeniu wersji przenośnej CI wykonało próbę instalacji i usuwania
  plików w tymczasowym katalogu domowym runnera. To nie jest test
  urządzenia użytkownika ani potwierdzenie pomiarów.
- Dla tego samego SHA potwierdzono poprawne wykonanie trzech pozostałych
  standardowych przebiegów push: WebUI API client, patient-log-privacy-regression
  i security-regression. Nie ma artefaktu ARM64 dla tego przebiegu.

| Artefakt | SHA-256 zewnętrznego ZIP-a GitHub Actions |
| --- | --- |
| [DEB `biofeedback_1.0.0_amd64.deb`](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50757062223/artifacts/17420370173) | `1f1496fd137ce58cfe085424f9615bf7ae9809cc74aa3f1bf2fa1e22605285aa` |
| [Wersja przenośna x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50757062223/artifacts/17419518135) | `254e6c83088e16a6593ec35d027311bbfd4432ae3eea1d1795ead23402967a1c` |

Artefakty wygasają 4 stycznia 2027 około 09:20 czasu polskiego.
Sumy z metadanych GitHub zgadzają się z logiem przesyłania. Nie są to
sumy wypakowanego DEB ani TAR.GZ. Nie pobierano ani nie uruchamiano
tych plików poza CI.
