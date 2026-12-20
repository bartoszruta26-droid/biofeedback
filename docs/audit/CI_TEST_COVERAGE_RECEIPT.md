# Czy zielone CI wykonało nowy test?

Zielony przebieg potwierdza wynik poleceń, które rzeczywiście uruchomiono.
Nie potwierdza wywołania wszystkich plików z katalogu testów ani sprawdzenia
klawiatury, czytnika ekranu lub urządzenia.

Przy odbiorze zmiany zapisz oddzielnie:

1. **Co sprawdzono lokalnie:** nazwa testu lub pliku, polecenie, wynik i
   ograniczenia. Próba z atrapą interfejsu nie jest próbą w przeglądarce.
2. **Co sprawdziło CI:** odsyłacz do zadania, commit pobrany przez checkout
   i dokładne polecenie. Przy PR checkout może wskazywać techniczne
   połączenie z gałęzią bazową, nie końcówkę gałęzi PR ani zapis w `main`.
3. **Czy nowy przypadek został wykonany:** poszukaj nazwy scenariusza
   w logu. Sprawdź też, czy polecenie obejmuje plik. Jeśli plik nie jest
   wywołany, wpisz „nowy test zaliczony lokalnie; nieuruchamiany przez CI”,
   nawet gdy obie kontrole są zielone.

## Przykład: niezależne odświeżanie WebUI, 20 grudnia 2026

[PR #1703](https://github.com/bartoszruta26-droid/biofeedback/pull/1703)
zmienia `platforms/webui/archive-refresh-independent-busy.test.js`.
[Lokalny scenariusz w tej rewizji](https://github.com/bartoszruta26-droid/biofeedback/blob/4eed7c3f390afc3d4f771e729cee6be8b910b1b2/platforms/webui/archive-refresh-independent-busy.test.js)
sprawdza, czy opóźniona odpowiedź nie usuwa znacznika zajętości
nowszego odświeżenia.

[Zadanie WebUI](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50685111195/job/156399300859)
pobrało techniczne połączenie `38a9d53` i zaliczyło 292/292 istniejących
testów. Uruchomiono trzy wskazane pliki:
`api-client.test.js`, `app-history.test.js` i `app-navigation.test.js`.
Osobny plik zmieniony w tym PR nie jest na liście; wynik 292/292 nie
obejmuje tego przypadku. Lokalna próba tego pliku używała atrapy DOM,
nie przeglądarki. Nie jest to dowód wdrożenia lub scalenia.

Wynik dotyczy wymienionego zadania. Przy kolejnym PR odczytaj jego log
na nowo zamiast zakładać, że lista plików się nie zmieniła.
