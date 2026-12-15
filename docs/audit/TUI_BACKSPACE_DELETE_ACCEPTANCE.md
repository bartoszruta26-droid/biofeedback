# TUI: Backspace i Delete nie zmieniają modułu

Próbę wykonaj na ekranie głównym izolowanej instancji testowej, poza edycją tekstu. Nie podłączaj urządzenia i nie uruchamiaj pomiaru ani treningu.

1. Ustaw terminal na co najmniej 72 kolumny i 25 wierszy. Przesuń zaznaczenie strzałką, ale nie otwieraj zaznaczonej pozycji. Zapisz nazwę pozycji zaznaczonej i otwartego modułu.
2. Naciśnij kolejno Backspace i Delete. Po każdym klawiszu obie nazwy powinny pozostać bez zmian. Klawisze nie są skrótami do zamknięcia programu ani do zatwierdzenia pozycji.
3. Naciśnij strzałkę w dół jako próbę kontrolną. Zaznaczenie powinno się przesunąć, a otwarty moduł pozostać ten sam.

W izolowanym pseudoterminalu `xterm-256color` sprawdzono kody Backspace, Delete oraz strzałki w dół z włączonym rozpoznawaniem klawiszy przez ncurses. Sprawdzono też brak obsługi kodów usuwania w przełączniku głównej pętli. Nie uruchamiano całej aplikacji.
