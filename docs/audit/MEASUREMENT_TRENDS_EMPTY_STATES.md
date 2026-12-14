# Pomiary: jak odczytać pusty panel trendów

W **Pomiary → Ustawienia karty** włącz **Pokaż trendy**. Ukrycie panelu to zmiana widoku, nie usunięcie sesji. Pusty panel interpretuj według komunikatu, a nie tylko braku wykresu.

| Komunikat | Co widać w bieżącym kontekście |
|---|---|
| **Wybierz kartotekę pacjenta, aby wyświetlić trendy.** | Nie wybrano kartoteki. Nie sprawdzono w ten sposób, czy gdzieś istnieją zapisane sesje. |
| **Brak zapisanych sesji pomiarowych dla tego pacjenta.** | W bieżącej kartotece nie wczytano żadnej sesji do panelu. Komunikat nie potwierdza stanu innych kartotek ani samego zapisu na dysk. |
| **Zapisane sesje nie zawierają serii pomiarowych.** | Panel wczytał co najmniej jedną sesję, lecz nie znalazł serii dla wykresu. Brak wykresu nie oznacza tu braku sesji. |

Do próby porównaj lokalny pusty profil, fikcyjną kartotekę bez sesji i osobną fikcyjną kartotekę z wczytaną syntetyczną sesją bez serii. Zapisz osobno komunikat, widoczność panelu i obecność tabeli. Nie używaj urządzenia ani rzeczywistych danych.

[Kod panelu](../../src/tab/MeasurementTab.cpp) rozróżnia te ścieżki. To instrukcja do próby w aplikacji, nie potwierdzenie uruchomienia Qt ani odczytu pliku.
