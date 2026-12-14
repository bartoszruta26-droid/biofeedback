# WebUI: brak dopasowań, puste archiwum i błąd odczytu

Próba odbioru z lokalnym atrapowym API, bez urządzeń, archiwów rzeczywistych
i danych osobowych. Wystarczą dwa fikcyjne identyfikatory, np. `DEMO-A`
i `DEMO-B`. W panelu sieciowym obserwuj wyłącznie żądania listy sesji.

| Próba | Oczekiwany wynik |
| --- | --- |
| Odśwież listę z dwiema sesjami, wpisz `DEMO-A`, następnie `NIE-ISTNIEJE`. | Najpierw widać jedną sesję; potem komunikat o braku pasujących sesji i licznik 0/2. Samo filtrowanie nie wysyła nowego żądania listy. |
| Wyczyść pole wyszukiwania. | Wracają obie pobrane sesje bez dodatkowego odświeżenia. |
| Pozostaw dowolny filtr, ustaw w atrapie poprawną pustą odpowiedź i odśwież ręcznie. | Komunikat mówi o braku zapisanych sesji, nie o braku dopasowań. |
| Zacznij ponownie od dwóch sesji, ustaw w atrapie nieudany odczyt i odśwież ręcznie. | Poprzednie wiersze znikają na czas odczytu, a po niepowodzeniu komunikat mówi o błędzie odświeżenia. Nie sugeruje, że archiwum jest puste. |

Zanotuj przeglądarkę oraz osobno treść komunikatu, widoczną listę i liczbę
żądań. Nie zaliczaj próby na podstawie samego zniknięcia wierszy.

[Kod stanów WebUI](../../platforms/webui/app.js) i
[istniejące testy syntetyczne](../../platforms/webui/app-history.test.js).
Powyższy scenariusz opisano na podstawie kodu i testów; nie wykonano go
w uruchomionej przeglądarce.
