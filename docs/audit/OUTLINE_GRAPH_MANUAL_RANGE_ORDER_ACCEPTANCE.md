# Konspekty: próba korekty ręcznych granic osi Y

Otwórz **Konspekty → Wykres** w pustym profilu testowym, bez czujnika i bez sesji. Wyłącz **Autoskalowanie Y**. Zatwierdzaj wpisy w polach i sprawdzaj wartości wyświetlane po zatwierdzeniu. Zapisuj liczby z separatorem używanym w danym środowisku.

| Stan początkowy | Zmiana | Oczekiwane granice |
| --- | --- | --- |
| Minimum 0, maksimum 100 | Ustaw minimum na 100 | Minimum 100, maksimum 100,01 |
| Minimum 0, maksimum 100 | Ustaw minimum na 120 | Minimum 120, maksimum 120,01 |
| Minimum 120, maksimum 120,01 | Ustaw maksimum na 130 | Minimum 120, maksimum 130: poprawna para pozostaje bez korekty |
| Minimum 0, maksimum 100 | Ustaw maksimum na −1 | Minimum 0, maksimum 0,01: korekta nie obniża minimum |

Przed drugim wierszem użyj **Domyślna prezentacja** i ponownie wyłącz autoskalowanie, aby odtworzyć stan początkowy. W trzecim wierszu kontynuuj od wyniku drugiego. Przed czwartym przywróć ustawienia i ponownie wyłącz autoskalowanie. Do pola maksimum dojdź klawiszem Tab i sprawdź liczbę po zatwierdzeniu wpisu; nie wystarczy obserwacja wykresu. Nie zmieniaj okna bufora. Na koniec przywróć **Domyślna prezentacja**.

To plan testu interfejsu, nie wynik uruchomienia. [Kod karty](../../src/tab/OutlineTab.cpp) określa poprawkę: jeśli minimum nie jest mniejsze od maksimum, aplikacja podnosi maksimum o 0,01 powyżej minimum (z osobną obsługą górnej granicy pola). Plan dotyczy prezentacji pustego wykresu, nie interpretacji pomiarów.
