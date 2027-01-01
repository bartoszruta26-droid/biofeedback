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

## Przykład: nowa asercja w istniejącym teście CTest, 21 grudnia 2026

[PR #1757](https://github.com/bartoszruta26-droid/biofeedback/pull/1757)
dodaje kontrolę dziesięciu liczników i etykiet w podsumowaniu Loggera.
Zmiana nie tworzy osobnego testu CTest: `testDiagnosticSummary()` jest
wywołany na początku programu `logger_regression`.

Dwa zadania pobrały techniczne połączenie
`87ac7295fcee008dbeb89defae6d0d6c1f1dc440` z podstawą
`2dc8122a63d91d752ceb02cabb7c41e3304ad57c` i końcówką PR
`118c5a253c1b92ebec7c75ac5d61e0f7a448e0ba`.
[Plik testu w pobranej rewizji](https://github.com/bartoszruta26-droid/biofeedback/blob/87ac7295fcee008dbeb89defae6d0d6c1f1dc440/tests/logger_regression.cpp)
zawiera nową kontrolę i wywołuje ją z włączonymi asercjami.

- [Linux x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50787452615/job/156729010173):
  Release 52/52, Debug 52/52; `logger_regression` zaliczony w obu.
- [Linux ARM64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50787452433/job/156729008860):
  Release 52/52, Debug 52/52; `logger_regression` zaliczony w obu.

Sprawdzenie logu, drzewa i wywołania funkcji razem potwierdza wykonanie
nowej kontroli, choć jej nazwa nie pojawia się osobno w CTest. Nie
oznacza to scalenia PR do `main`, wdrożenia ani sprawdzenia na urządzeniu
użytkownika. Pozostałe zielone zadania nie są dodatkowymi dowodami
wykonania tej asercji bez sprawdzenia ich logów.
