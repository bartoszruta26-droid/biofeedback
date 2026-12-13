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
