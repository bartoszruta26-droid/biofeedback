# Linux: jak odczytać wynik lokalnego launchera

Zakres dotyczy `run.sh` w rozpakowanym pakiecie przenośnym. Launcher
szuka pliku `biofeedback` obok siebie, a nie w katalogu, z którego go
wywołano, ani w `PATH`. Nie zastępuje brakującego pliku inną kopią.

| Obserwacja | Wniosek i następny krok |
| --- | --- |
| Kod 127 i komunikat „nie znaleziono programu w katalogu pakietu” | Pliku nie znaleziono obok launchera. Sprawdź, czy archiwum rozpakowano w całości. Nie kopiuj samego `run.sh` do innego folderu. |
| Kod 126 i komunikat „programu w katalogu pakietu nie można uruchomić” | Plik obok launchera nie jest zwykłym plikiem wykonywalnym lub nie można go uruchomić. Sprawdź zawartość pakietu i zgodność z systemem. Nie uruchamiaj go z `sudo`. |
| Kod 127 i komunikat o nierozpoznanym dowiązaniu launchera | Nie odnaleziono pliku wskazanego przez skrót. Sprawdź, czy skrót nadal prowadzi do istniejącego `run.sh` z właściwego pakietu. |
| Program wypisał własny wynik i zakończył się kodem innym niż zero | Po uruchomieniu programu launcher przekazuje jego kod wyjścia. Sam kod, nawet 126 lub 127, nie rozstrzyga, czy błąd powstał w launcherze, czy w uruchomionym programie. |

Regularny plik z prawem wykonania też może nie wystartować, np. gdy
brakuje wskazanego interpretera. Wtedy launcher dodaje komunikat „programu
w katalogu pakietu nie można uruchomić”, ale przekazuje kod błędu
uruchomienia. Zapisz kod i komunikat z wyjścia błędów osobno. Nie dołączaj
logów z danymi użytkownika.

## Sprawdzenie bez uruchamiania Biofeedbacku

Z katalogu repozytorium uruchom:

```sh
python3 -m unittest discover -s tests -p 'test_linux_launcher_missing_executable.py'
python3 tests/linux_launcher_exit_status_acceptance.py
```

Pierwszy test odróżnia m.in. nieudany start od uruchomionej atrapy, która
sama kończy się kodem 127. Drugi sprawdza przekazanie kodów wyjścia oraz
rozdzielenie wyjścia zwykłego i wyjścia błędów. Oba używają wyłącznie
tymczasowych plików i nie sprawdzają działania zainstalowanej aplikacji.

[Kod launchera](../../packaging/linux/run.sh) · [Instalacja w Linux](../INSTALL_LINUX.md)
