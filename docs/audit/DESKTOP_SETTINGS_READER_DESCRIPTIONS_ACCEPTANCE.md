# Desktop Qt: etykiety i opisy ustawień w czytniku ekranu

Użyj pustego profilu testowego na Desktop Qt, bez urządzenia i bez danych. Otwórz **Aplikacja → Ustawienia programu**. Włącz używany na danym pulpicie czytnik ekranu. Nie zatwierdzaj zmian.

| Kontrolka | Sprawdź nazwę | Sprawdź opis po zażądaniu szczegółów |
| --- | --- | --- |
| Rozmiar menu i kart | Nazwa kontrolki nie jest samą wartością „Kompaktowy” lub „Wygodny”. | Zmiana dotyczy rozmiaru nawigacji, nie ustawień pomiaru. |
| Motyw menu i pulpitu | Nazwa kontrolki odróżnia ją od listy rozmiaru. | Zakres obejmuje menu, główne zakładki i pulpit, nie kolory wykresów. |
| Anuluj | Nazwa nie jest „Zastosuj”. | Niezastosowane zmiany nie zostaną zapisane. |

Przejdź do każdej kontrolki klawiszem Tab. Zapisz osobno odczytaną nazwę, bieżącą wartość i opis. Jeżeli opis nie jest wypowiedziany automatycznie, użyj polecenia szczegółów lub inspektora dostępności. Wynik w inspektorze nie zastępuje odczytu przez czytnik: gdy czytnik nie potrafi wypowiedzieć opisu, zapisz to osobno. Na koniec wybierz **Anuluj** i sprawdź, czy wygląd profilu pozostaje bez zmian.

[Kod Desktop Qt](../../src/gui/MainWindow.cpp) wiąże etykiety z listami i ustawia opisy. Ta karta nie potwierdza, jak odczyta je konkretna konfiguracja Qt i czytnika. Odrębnie przeprowadzana jest [próba stosowania ustawień bez przełączania karty](DESKTOP_SETTINGS_APPLY_KEEP_ACTIVE_CARD_ACCEPTANCE.md).
