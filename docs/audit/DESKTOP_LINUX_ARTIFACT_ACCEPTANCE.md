# Desktop Linux: czego dowodzą dwa artefakty CI

W przebiegu **Linux desktop GUI build** mogą powstać dwa różne artefakty. Przed odbiorem zanotuj wersję kodu z przebiegu, nazwę zadania i nazwę sprawdzanego artefaktu. Oba są tworzone z kompilacji Release w katalogu `build`, a nie z osobnej kompilacji Debug.

| Artefakt | Co sprawdza istniejący przebieg | Czego z tego nie wynika |
|---|---|---|
| `biofeedback-linux-deb` | CPack tworzy DEB, a kontrola zawartości potwierdza wpisy programu, pliku `.desktop` i ikony. | Nie jest to dowód, że pakiet został zainstalowany w docelowym systemie lub że menu i aplikacja działają po instalacji. |
| `biofeedback-linux-x86_64-ubuntu22.04` | Pakiet lokalny korzysta z kompilacji Release. Przed spakowaniem CI uruchamia instalację i odinstalowanie z testowym katalogiem domowym oraz kontroluje plik uruchamiający i wpis menu w tym katalogu. | Nie jest to próba instalatora DEB ani otwarcia okna Qt z pobranego archiwum. |

Przy odbiorze zanotuj osobno wynik sprawdzenia zawartości pakietu, instalacji, uruchomienia okna i działania wpisu w menu. Nie zastępuj brakującej próby jednego artefaktu wynikiem drugiego. [Definicja przebiegu](../../.github/workflows/desktop-gui-build.yml) jest źródłem powyższego opisu; nie wykonano dodatkowej kompilacji ani instalacji.
