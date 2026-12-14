# Pomiary: klawiaturowe anulowanie wyboru pliku

Otwórz kartę **Pomiary** w pustym profilu testowym. Nie zaczynaj pomiaru,
nie otwieraj kartoteki i nie podłączaj czujnika. Użyj pustego katalogu
próbnego, bez wybierania plików do importu.

| Polecenie w menu **Wczytaj…** | Okno i filtr do sprawdzenia |
| --- | --- |
| **Wczytaj statystyki CSV…** | **Wczytaj statystyki pomiaru**, pliki CSV. |
| **Wczytaj sesję JSON…** | **Wczytaj sesję pomiarową**, pliki JSON. |

Dla każdego wiersza użyj klawiatury: przejdź do przycisku **Wczytaj…**,
wybierz odpowiednią pozycję strzałkami i Enterem, a następnie naciśnij
Esc w oknie wyboru pliku. Sprawdź, czy zamknęło się tylko okno i czy
karta nadal pokazuje ten sam pusty stan, bez komunikatu o imporcie.

Zanotuj oddzielnie rzeczywiste miejsce fokusu po zamknięciu każdego okna
i to, czy można wrócić klawiszem Tab lub Shift+Tab do **Wczytaj…**.
Nie zakładaj, że system przywróci fokus do tej samej kontrolki.

[Kod karty](../../src/tab/MeasurementTab.cpp) prowadzi do dwóch różnych
okien i w obu przypadkach wraca przed importem, jeśli brak wybranej
ścieżki. Nie uruchamiano tej próby w Qt.
