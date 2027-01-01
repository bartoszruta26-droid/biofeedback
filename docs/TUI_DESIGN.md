# ⌨️ Biofeedback — projekt i stan interfejsu terminalowego TUI

> 📘 Aktualizacja kontraktu zapisu: 2026-12-05 • Zakres: `src/tui/main.cpp`, `src/tui/TuiModel.cpp`, `MeasurementSerialAdapter`, `HttpApiClient`  
> Status: działający klient terminalowy z ograniczonym zakresem funkcji; bez pełnego parytetu z Desktop.

## 1. Cel i granice odpowiedzialności

TUI jest osobnym klientem C++17 opartym na ncurses. Loguje się do wspólnego API w celu odczytu kart pacjentów i zapisu archiwów, ale obsługuje lokalny port szeregowy bezpośrednio przez `SerialCommunication` i `MeasurementSerialAdapter`. Nie korzysta obecnie z serwerowej `AcquisitionService` do pozyskiwania próbek.

## 2. Moduły

- **Pulpit** — stan połączenia i ostatnia próbka.
- **Pomiary** — podgląd próbek z lokalnego adaptera; próbki są buforowane do archiwizacji.
- **Pacjenci** — lista pobrana z API i wybór pacjenta do przypisania archiwum.
- **Trening** — lokalna detekcja powtórzeń, serie, cel siły, pauza i odpoczynek.
- **Urządzenia** — skanowanie portów, wybór, połączenie i rozłączenie lokalnego portu szeregowego.
- **Diagnostyka** — liczby próbek poprawnych/odrzuconych i parametry ostatniego powtórzenia.
- **Ustawienia** — skróty i stała domyślna prędkość transmisji.

## 3. Przepływ danych i archiwizacja

1. Po uruchomieniu TUI loguje użytkownika przez API i pobiera listę kart z kolekcji `patients`.
2. W module Pacjenci operator wybiera kartę strzałkami lewo/prawo. Wybór jest opcjonalny; interfejs jawnie dopuszcza archiwizację bez przypisania pacjenta.
3. Port szeregowy jest otwierany lokalnie przez `SerialCommunication`. Adapter przekazuje próbki do lokalnej instancji `MeasurementEngine`.
4. Próbki w jednostce skalibrowanej są normalizowane z gramów do kilogramów, a następnie siła do obliczeń treningowych jest wyliczana jako masa × 9,80665 m/s².
5. Archiwum pomiarowe zawiera próbki i jest wysyłane do kolekcji `measurements` przy rozłączeniu urządzenia lub zamknięciu TUI. Bufor sesji jest ograniczony do 100 000 próbek.
6. Archiwum treningowe jest wysyłane do `training-sessions`, a podsumowanie do `training-results`. Zapis zawiera `patient_id`, jeśli operator wybrał pacjenta; w przeciwnym razie pole jest puste.
7. Zapis pomiaru utrzymuje niezmienny ładunek i identyfikator żądania aż do potwierdzenia serwera. Nie usuwa niepotwierdzonych próbek. Przepełnienie bufora oznacza archiwum jako niekompletne i zapisuje liczbę odrzuconych próbek.
8. Zapis treningu wymaga potwierdzenia rekordu sesji i rekordu wyniku. Ponowienie używa tych samych identyfikatorów; do zakończenia zapisu nie można uruchomić nowej sesji ani zmienić jej parametrów.
9. Przypisanie pacjenta jest utrwalane przy rozpoczęciu pomiaru lub treningu. Zmiana pacjenta jest blokowana przy aktywnym połączeniu lub oczekującym archiwum. Zapisy wymagają serwera deklarującego `resource_create_replay_v1`.
10. Kolejka pozostaje w pamięci procesu. Nie zapewnia odzyskania niezapisanych danych po awarii, utracie zasilania ani wymuszonym zakończeniu. Dwa rekordy treningu nie stanowią jednej transakcji.

## 4. Sterowanie

Minimalny rozmiar terminala: 72 kolumny × 25 wierszy. Po zmniejszeniu okna do rozmiaru poniżej tego minimum aplikacja pokazuje komunikat zamiast paneli; nadal można podjąć bezpieczną próbę zapisu i wyjścia. Nie przyjmuje ukrytych poleceń zmieniających sesję ani odrzucających dane.

- Strzałki góra/dół — wybór modułu.
- Enter — otwarcie wybranego modułu.
- Home / End — przejście zaznaczenia do pierwszego lub ostatniego modułu; Enter otwiera wybrany moduł. Główna nawigacja pozostaje widoczna niezależnie od aktywnej karty, a skróty specjalistyczne są wyświetlane w osobnym wierszu.
- W module Pacjenci: strzałki lewo/prawo — wybór pacjenta; A — świadome wyczyszczenie przypisania; R — odświeżenie listy. Zmiana przypisania jest możliwa tylko poza aktywną sesją i po potwierdzeniu oczekujących archiwów. Nieudany odczyt oznacza listę jako nieaktualną.
- W module Urządzenia: strzałki lewo/prawo — wybór portu; C — połączenie; D — rozłączenie lub ponowienie zapisu oczekującego pomiaru; R — ponowne skanowanie.
- W module Trening: S — start/stop; P — pauza/wznowienie; E — wybór zestawu ćwiczeń; + / - — cel siły; [ / ] — liczba serii; , / . — liczba powtórzeń; ; / ' — czas odpoczynku.
- W module Trening: R — ponowienie oczekującego zapisu.
- Q lub Esc — próba zakończenia z zapisem; niepotwierdzone dane blokują zwykłe wyjście. Dwukrotne X pozwala świadomie odrzucić te dane i kończy proces kodem błędu.

### Zaznaczenie a otwarty moduł

W menu `>` oznacza pozycję zaznaczoną klawiaturą, a `*` moduł otwarty po
prawej. Oba znaki mogą wskazywać jeden wiersz. Strzałki i Home/End przesuwają
tylko `>`; dopiero Enter przenosi `*` i zmienia panel. Drugi wiersz podpowiedzi
opisuje moduł oznaczony `*`, nie pozycję pod `>`. Dlatego przed użyciem
skrótu właściwego dla modułu najpierw go otwórz.

Próba bez sprzętu i danych: w testowym terminalu od co najmniej 72 × 25
przejdź na **Pulpit** przez Home i Enter. Naciśnij End: `>` ma wskazać
**Ustawienia**, a panel i `*` mają pozostać na Pulpicie. Naciśnij Enter i
sprawdź, czy oba znaki są przy Ustawieniach. Naciśnij strzałkę w dół: na
ostatniej pozycji zaznaczenie nie powinno zawinąć się na pierwszą. W tej
próbie nie używaj klawiszy łączenia, zapisu ani odrzucania danych.

Scenariusz sprawdzono w [kodzie TUI](../src/tui/main.cpp); próby w
uruchomionym terminalu nie wykonano.

Domyślny plan treningowy to 3 serie po 8 powtórzeń, cel 50 N i odpoczynek 60 sekund. Zakresy regulacji wynikają z implementacji w `src/tui/main.cpp`.

## 5. Ograniczenia

- TUI nie tworzy ani nie edytuje kart pacjentów.
- TUI nie implementuje silnika gier ani nie zapisuje wyników gier.
- Wybór pacjenta nie jest obowiązkowy, więc operator może zapisać archiwum bez przypisania do osoby.
- Połączenie sprzętowe jest lokalne; TUI nie uruchamia ani nie zatrzymuje serwerowej sesji akwizycji.
- Bufor pomiarów i historia ostatnich próbek są przechowywane w pamięci procesu; archiwizacja następuje dopiero przy rozłączeniu lub wyjściu.
- Kalibracja nie jest wykonywana z poziomu opisanego TUI; tor wymaga poprawnie skalibrowanych danych firmware oznaczonych `CAL:1`.

## 6. Tryby bez interfejsu curses

- `biofeedback_tui --status` — szybka próba uruchomienia trybu tekstowego. Komunikaty `TUI: ready`, `Sensor: disconnected` i `Measurement: idle` opisują domyślny stan nowego wywołania. Nie pokazują stanu innego otwartego TUI, gotowości API ani odczytu czujnika.
- `biofeedback_tui --list-ports` — lista portów wykrytych przez adapter systemowy.
- `biofeedback_tui --version` i `--help` — informacje o programie.

Polecenia **--help**, **--version** i **--status** kończą się przed logowaniem
oraz uruchomieniem interfejsu klawiaturowego. Nie używaj ich jako dowodu, że
fokus, skróty, pomiar lub połączenie działają. [Kod uruchomienia](../src/tui/main.cpp)
pozwala odróżnić szybki test konsoli od próby interaktywnej.

## 7. Budowanie

Zainstaluj `libncurses-dev`, a następnie:

```bash
cmake -S . -B build
cmake --build build --target biofeedback_tui
./build/biofeedback_tui
```

Jeśli ncurses nie jest dostępne, CMake pomija wyłącznie program TUI.

## 8. Weryfikacja

W repozytorium znajdują się testy `tui_model_regression`, `measurement_engine_regression`, `repetition_detector_regression`, `training_session_clock_regression` oraz testy integracji akwizycji i protokołu. Testy automatyczne nie potwierdzają poprawności kalibracji fizycznego czujnika ani trwałości niezapisanych buforów TUI.

### Próba ręczna: nawigacja w małym terminalu

Użyj lokalnej instancji testowej z pustą, fikcyjną listą. Nie podłączaj czujnika, nie uruchamiaj treningu i nie używaj prawdziwej kartoteki.

1. Ustaw terminal na **72 × 25**. Sprawdź, czy pod panelami widać osobno wiersz nawigacji z klawiszami Home, End, Enter i Q/Esc oraz wiersz skrótów bieżącego modułu.
2. Naciśnij End, ale jeszcze nie Enter. Zaznaczenie przechodzi na ostatni moduł, a otwarta karta i jej skróty się nie zmieniają. Naciśnij Enter: otwiera się ostatni moduł. Powtórz próbę z Home i pierwszym modułem.
3. Zmniejsz okno do **71 × 25**, a w osobnej próbie do **72 × 24**. W obu przypadkach zamiast paneli widać komunikat o wymaganym rozmiarze i podpowiedź Q/Esc. Naciśnij End i Enter; po powrocie do 72 × 25 otwarta karta i zaznaczenie powinny pozostać bez zmian.

4. Sprawdź osobno **uruchomienie** w już za małym terminalu: w lokalnej instancji testowej zakończ pustą sesję, ustaw **71 × 25** i ponownie uruchom interfejs. Po dojściu do ekranu terminalowego program powinien wrócić do powłoki z komunikatem `Terminal must be at least 72x25 characters.` i niezerowym kodem zakończenia. To nie jest ten sam stan co zmniejszenie działającego okna w kroku 3. Zwiększ okno i uruchom program ponownie; samo zwiększenie nie przywróci procesu, który zakończył działanie.

Test `tui_model_regression` sprawdza długość i treść skrótów. Nie zastępuje tej próby: nie sprawdza rysowania w ncurses ani wysyłania klawiszy przez terminal.

### Izolowane próby klawiatury i rozmiaru

Z katalogu repozytorium, w Linuksie z Pythonem 3, kompilatorem C++17,
nagłówkami i biblioteką ncursesw oraz wpisem terminfo `xterm`:

| Polecenie | Co sprawdza | Czego nie sprawdza |
| --- | --- | --- |
| `python3 tests/tui_keypad_pty_regression.py` | Rzeczywiste sekwencje klawiszy w prywatnym pseudoterminalu; oddzielnie zaznaczoną pozycję i otwarty moduł. | Rysowania w wąskim oknie i logowania do API. |
| `python3 tests/tui_curses_resize_regression.py` | Widok w prywatnym buforze ncurses poniżej minimum oraz przywrócenie znaczników i skrótów po powiększeniu. | Obsługi fizycznych klawiszy w docelowym emulatorze terminala. |

Obie próby budują wyizolowany fragment, nie uruchamiają pełnego TUI i nie
używają kartoteki ani czujnika. Brak pliku `curses.h` oznacza brak
nagłówków do kompilacji, a nie niezaliczoną nawigację. Odnotuj oba wyniki
osobno; do odbioru na docelowym terminalu nadal służy powyższa próba ręczna.
