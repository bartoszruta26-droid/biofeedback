# Test restartu Treningu: uruchom pełny scenariusz

W testowej kompilacji Qt uruchom zarejestrowany test `training_tab_process_restart_regression` przez CTest. Nie podawaj trybu potomnego do polecenia CTest: rejestracja uruchamia binarkę bez argumentów i ustawia platformę `offscreen`.

Sam program testowy bez argumentów tworzy tymczasowy katalog i uruchamia kolejne procesy potomne, przekazując im wspólną ścieżkę. Etapy m.in. zapisują fikcyjny stan aktywny, po czym odczytują go w nowym procesie i sprawdzają dalszy powrót ze stanu odpoczynku. Osobne wywołanie jednego trybu nie jest dowodem przejścia całej sekwencji. Nie podawaj rzeczywistego katalogu danych aplikacji jako ścieżki roboczej.

Zanotuj SHA, nazwę testu, jego kod zakończenia i, w razie błędu, pierwszy zgłoszony `Restart stage failed` wraz z nazwą etapu. Błąd uruchomienia Qt przed startem etapów raportuj jako brak próby restartu. Zaliczenie offscreen nie jest próbą z prawdziwym urządzeniem ani oceną wyglądu okna.

[Rejestracja w CMake](../../CMakeLists.txt) i [program testu](../../tests/training_tab_process_restart_regression.cpp) potwierdzają różnicę między orkiestracją bez argumentów a pojedynczym procesem potomnym. Tego scenariusza nie uruchomiono podczas przygotowania instrukcji.
