# Desktop: rozróżnienie dwóch akcji menu Zapisz

Użyj pustego profilu testowego bez urządzeń, kartoteki i aktywnej sesji.
Przejdź w karcie **Pomiary** klawiszem **Tab** do **Zapisz…**.
Otwórz menu, a następnie wybieraj pozycje strzałkami i klawiszem **Enter**.

| Pozycja lub działanie | Oczekiwany wynik |
| --- | --- |
| **Eksport statystyk do CSV…** | Pojawia się okno **Eksport statystyk pomiaru** z filtrem CSV. Zamknij je przez **Anuluj**. Nie powinien powstać plik. |
| **Zapisz sesję w kartotece (JSON)** | W pustej sesji pojawia się ostrzeżenie o braku zakończonych powtórzeń do zapisania, nie okno wyboru ścieżki. Zamknij ostrzeżenie bez tworzenia kartoteki. |
| Otwarcie menu, strzałka, następnie **Esc** bez wyboru | Menu się zamyka; nie otwiera się okno zapisu ani ostrzeżenie. Sprawdź, czy klawiaturą można ponownie dotrzeć do **Zapisz…**. |

Zanotuj nazwę wybranej akcji i miejsce, do którego rzeczywiście wrócił fokus.
Nie wykonuj pomiaru tylko po to, by odblokować zapis JSON. Test nie sprawdza
zapisu istniejącej sesji ani archiwum. Rozróżnienie akcji wynika z
[kodu karty](../../src/tab/MeasurementTab.cpp); nie uruchamiano Qt.
