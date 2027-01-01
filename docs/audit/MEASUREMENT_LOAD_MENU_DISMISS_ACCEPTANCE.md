# Pomiary: zamknięcie menu Wczytaj bez wyboru

W pustym profilu testowym otwórz kartę **Pomiary** bez czujnika i bez
aktywnej sesji. Ta próba dotyczy zamknięcia samego menu, zanim otworzy
się okno wyboru pliku.

1. Klawiszem Tab przejdź do **Wczytaj…** i otwórz menu klawiaturą.
   Sprawdź, czy są dwie pozycje: **Wczytaj statystyki CSV…** i
   **Wczytaj sesję JSON…**.
2. Przenieś zaznaczenie strzałką bez potwierdzania. Naciśnij **Esc**.
   Menu ma się zamknąć bez okna wyboru pliku, komunikatu o imporcie
   i zmiany aktywnej karty.
3. Zapisz rzeczywiste miejsce fokusu. Klawiaturą wróć do **Wczytaj…**
   i ponownie otwórz menu. Sprawdź, że obie pozycje nadal są dostępne.
   Zamknij je przez Esc, bez uruchamiania żadnego importu.

[Źródło karty](../../src/tab/MeasurementTab.cpp) przypisuje polecenia
wczytania do aktywacji pozycji menu. Próba w Qt pozostaje do wykonania.

## Gdy Esc działa inaczej w menu i w oknie pliku

| Co było na ekranie przed Esc? | Jak zapisać wynik? |
| --- | --- |
| Lista poleceń **Wczytaj…**, bez otwartego okna pliku. | Sprawdź zamknięcie menu i możliwość ponownego otwarcia. Jeżeli pojawił się wybór pliku mimo braku Enter, zgłoś nieoczekiwane uruchomienie polecenia. |
| Okno wyboru CSV lub JSON otwarte po Enter. | Wykonaj [osobną próbę anulowania okna wyboru](MEASUREMENT_LOAD_CANCEL_KEYBOARD_ACCEPTANCE.md). Zapisz nazwę formatu i fokus po zamknięciu; nie zaliczaj jej jako próby zamknięcia samego menu. |

W obu próbach zacznij bez aktywnego pomiaru ani zawartości sesji. Jeśli
aplikacja ostrzega przed zastąpieniem niezapisanych danych jeszcze przed
wyborem pliku, zapisz to jako zadziałanie ochrony sesji. Nie resetuj
rzeczywistej sesji na potrzeby testu.
