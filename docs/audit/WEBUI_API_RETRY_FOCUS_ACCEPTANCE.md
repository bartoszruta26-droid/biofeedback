# WebUI: fokus i czas przy ponowieniu kontroli API

Użyj lokalnej instancji z kontrolowaną odpowiedzią testową. Nie zmieniaj
ustawień działającej usługi, nie otwieraj kartotek ani nie używaj czujnika.

1. W **Diagnostyce** poczekaj na zakończenie pierwszej próby. Zanotuj
   stan i czas z wiersza **Ostatnia zakończona próba**.
2. Przygotuj krótkie opóźnienie następnej odpowiedzi testowej. Przejdź
   Tabem do **Sprawdź API ponownie** i naciśnij Enter. Stan ma przejść na
   **Sprawdzanie…**, fokus ma pozostać na przycisku, a czas nadal ma
   opisywać poprzednią zakończoną próbę. Powtórne naciśnięcie nie powinno
   zlecić drugiej równoległej kontroli.
3. Po odpowiedzi sprawdź stan końcowy, uaktualnienie czasu i ponowną
   dostępność przycisku. Powtórz z kontrolowanym błędem odpowiedzi:
   zakończenie próby z błędem również powinno uaktualnić czas.

Zapisz oddzielnie fokus, komunikat i liczbę wywołań testowego API.
Jeśli oba zakończenia przypadają na tę samą wyświetloną sekundę, powtórz
z większym odstępem. Zobacz [znaczenie stanów](../../platforms/webui/STATUS_GUIDE.md).
[Kod](../../platforms/webui/app.js) potwierdza obsługę przycisku i czas
zakończenia. Próby w przeglądarce nie wykonano.
