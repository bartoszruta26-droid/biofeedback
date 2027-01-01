# WebUI: kontrast systemowy i ograniczenie ruchu w menu mobilnym

Próba odbioru dla lokalnej, izolowanej makiety interfejsu. Użyj wyłącznie
fikcyjnych danych albo pustych ekranów. Nie sprawdzaj urządzeń ani połączeń
z serwerem. Jeśli panel nie jest dostępny bez rzeczywistego logowania,
zapisz wynik jako „nie wykonano”.

| Krok | Czego szukać |
| --- | --- |
| Przy szerokości 600 px CSS włącz jednocześnie `forced-colors: active` i `prefers-reduced-motion: reduce`. | Obie preferencje są aktywne w tym samym oknie. Zanotuj nazwę przeglądarki i to, czy użyto ustawień systemu, czy emulacji. |
| Otwórz menu klawiaturą, a potem ustaw fokus na innej pozycji niż bieżąca. Niczego jeszcze nie aktywuj. | Panel pojawia się bez przesuwania. Bieżąca pozycja ma znacznik przy brzegu, a inna pozycja z fokusem ma osobny obrys. Widok i adres pozostają bez zmian. |
| Gdy fokus nadal jest wewnątrz menu, naciśnij Escape. | Menu znika bez przesuwania; fokus wraca na przycisk menu, jego obrys jest widoczny, a stan rozwinięcia zmienia się na zamknięty. |
| Wyłącz tylko ograniczenie ruchu i powtórz kroki. | Ustawienie animacji może zmienić przesuwanie panelu, nie powinno zmienić znacznika bieżącej pozycji ani przywracania fokusu. |

Zapisuj oddzielnie: **widoczność obu oznaczeń**, **ruch panelu**,
**pozycję fokusu po Escape**. Jeżeli emulacja zmienia tylko jedną
preferencję naraz, nie zastępuje tego scenariusza.

Podstawa: [reguły CSS menu](styles.css) oraz
[testy nawigacji](app-navigation.test.js).
Kontrole źródła i modelu klawiatury nie zastępują wykonania tych kroków
w przeglądarce.
