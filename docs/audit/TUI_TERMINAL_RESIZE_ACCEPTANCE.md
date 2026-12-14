# TUI: minimalny rozmiar i powrót po zwężeniu terminala

Próba odbiorowa w izolowanej instancji testowej z pustym profilem.
Nie podłączaj czujnika, nie otwieraj kart pacjentów i nie uruchamiaj treningu.
Jeśli nie masz gotowej lokalnej instancji testowej, odnotuj brak próby
zamiast używać normalnego profilu.

| Przypadek | Kroki | Oczekiwany wynik |
| --- | --- | --- |
| Za mały od początku | Uruchom w terminalu 71 × 25, a w osobnym przebiegu 72 × 24. | Po sprawdzeniu wymiarów nie pojawia się menu; proces kończy się błędem z komunikatem o minimum 72 × 25. |
| Zwężenie już działającego widoku | Zacznij przy 72 × 25. Klawiszami Home i Enter otwórz Pulpit; klawiszem End zaznacz Ustawienia bez otwierania. Zwęź do 71 × 25. Użyj Home i Enter, po czym przywróć 72 × 25. | W zwężonym widoku pojawia się komunikat o wymiarach. Po powrocie zaznaczone są nadal Ustawienia, a otwarty pozostaje Pulpit. Dopiero Enter w przywróconym widoku otwiera Ustawienia. |
| Bezpieczne wyjście ze zwężonego widoku | W osobnych przebiegach zwęź pusty widok i naciśnij Q albo Esc. | Polecenie wyjścia działa bez powiększania terminala; bez oczekujących danych proces kończy się sukcesem. |

Zapisz wymiary **kolumny × wiersze**, wyświetlony komunikat, stan menu po
przywróceniu oraz kody wyjścia. Nie myl odrzucenia przy starcie z trybem
komunikatu po zwężeniu. Szersze próby klawiszy wyjścia opisuje
[procedura wyjścia](TUI_EXIT_KEYS_ACCEPTANCE.md).

Próg wymiarów i zakres dopuszczonych klawiszy potwierdzono w
[kodzie TUI](../../src/tui/main.cpp). Próby interaktywnej nie wykonano.
