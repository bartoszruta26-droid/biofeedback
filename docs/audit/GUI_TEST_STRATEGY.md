# 🧪 Strategia testowania interfejsów Biofeedback

> 🕒 Dokument audytowy / planistyczny • Wnioski dotyczą wskazanego zakresu i momentu przeglądu; przed użyciem jako kryterium odbioru zweryfikuj bieżący kod.

## Warstwy testów

1. Jednostkowe: modele, walidacja, usługi domenowe, format próbek.
2. Kontraktowe: DTO, API HTTP, kody błędów, autoryzacja i zdarzenia.
3. Integracyjne: DeviceService, MeasurementEngine, repozytoria, sesje.
4. UI: nawigacja, formularze, stany puste/błędy/offline, dostępność.
5. E2E: scenariusz od logowania do zapisu sesji i raportu z użyciem symulatora sprzętu.
6. Sprzętowe: testy na Raspberry Pi/Arduino/HX711 w oddzielnym, oznaczonym środowisku.

## Obowiązkowe scenariusze

- brak urządzenia i ponowne połączenie;
- błędna ramka, CRC, timeout i przerwanie transmisji;
- zatrzymanie pomiaru i zamknięcie aplikacji;
- równoczesne próby rozpoczęcia pomiaru;
- brak uprawnień i wygasła sesja;
- dane pacjenta nie trafiają do logów;
- jednostki, znaczniki czasu i wersja kalibracji są zachowane;
- brak próbek nie generuje fikcyjnego wykresu;
- eksport/odtworzenie danych;
- responsywność Web i różne rozmiary ekranu Android.

## Integracja ciągła (CI): co faktycznie uruchamia się na GitHubie

| Obszar | Sprawdzenie zdefiniowane w repozytorium | Oddzielna próba nadal potrzebna |
|---|---|---|
| Desktop C++/Qt | [Budowa Linux i CTest](../../.github/workflows/desktop-gui-build.yml) oraz [wybrane regresje z sanitizerami](../../.github/workflows/sanitizer-regression.yml). | Ręczny odbiór klawiatury, renderowania i czytnika w Qt. |
| TUI | Model w CTest oraz [uruchomienie `--version`, `--status` i `--list-ports`](../../.github/workflows/security-regression.yml). | Klawisze, zmiana rozmiaru i fokus w interaktywnym terminalu. Test portu przez pseudoterminal nie jest próbą interfejsu TUI. |
| WebUI | [Sprawdzenie składni i testy Node klienta, historii i nawigacji](../../.github/workflows/webui-api-client.yml). | Renderowanie i fokus w prawdziwej przeglądarce oraz pełny przebieg z testową usługą. |
| Android | [Kompilacja `:app:assembleDebug`](../../.github/workflows/android-ui.yml). | Testy jednostkowe i uruchomienie na emulatorze nie wynikają z samej kompilacji. |
| API | Regresje kontraktu i błędów autoryzacji w CTest. | Próba pełnego przebiegu na izolowanej usłudze testowej. |

Tabela opisuje konfigurację, nie stan żadnego konkretnego przebiegu.
Przed scaleniem sprawdź wyniki wymaganych kontroli dla dokładnego SHA PR-u.

## Szybka kontrola bez urządzeń i kartotek

Uruchamiaj polecenia z katalogu głównego repozytorium i zapisz SHA
sprawdzanej wersji. Każde polecenie daje inny rodzaj dowodu:

| Kontrola | Polecenie | Czego zaliczenie nie potwierdza |
|---|---|---|
| Desktop Qt: odczyt deklaracji kontrolek i połączeń w źródle | `python3 tests/desktop_presentation_regression.py` | Uruchomienia Qt, działania klawiatury, renderowania ani odczytu przez czytnik. |
| WebUI: odpowiedzi HTTP, historia i fokus w symulacji | `node --test platforms/webui/api-client.test.js platforms/webui/app-history.test.js platforms/webui/app-navigation.test.js` | Działania przeglądarki z rzeczywistym DOM, połączenia z backendem ani sprzętem. |
| TUI: sam model, bez curses i sprzętu | `g++ -std=c++17 -Iinclude src/tui/TuiModel.cpp tests/tui_model_regression.cpp -o /tmp/biofeedback-tui-model && /tmp/biofeedback-tui-model` | Zachowania rzeczywistego terminala, pseudoterminala ani połączenia z urządzeniem. |

W raporcie rozdziel **test wykonany**, **kontrolę źródła** i **próbę ręczną
do wykonania**. Np. zaliczenie testu źródłowego Desktop nadal pozostawia
otwartą [próbę menu w Qt](DESKTOP_ABOUT_MENU_ACCEPTANCE.md). Zaliczenie
testów Node pozostawia otwartą [próbę zmiany szerokości w przeglądarce](WEBUI_MOBILE_TOGGLE_RESIZE_ACCEPTANCE.md).

## Opcjonalne próby izolowane: Qt i TUI

Te polecenia nie uruchamiają całej aplikacji ani urządzeń. Uruchom je
osobno; zielony standardowy przebieg CI nie jest wynikiem tych prób.

| Co sprawdza próba | Polecenie i wymagania |
|---|---|
| Esc, Enter i F1 w izolowanym oknie Pomocy (F1 tylko jeśli profil Qt je przypisuje) | `python3 tests/desktop_qt_menu_help_shortcut_regression.py`; PyQt5. |
| Miejsce na menu i jego etykiety przy trzech wielkościach tekstu | `python3 tests/desktop_qt_menu_text_size_acceptance.py`; PyQt5. |
| Komunikat i powrót menu po zmianie rozmiaru bufora terminala | `python3 tests/tui_curses_resize_regression.py`; C++17, nagłówki i biblioteka ncursesw, terminfo xterm. |
| Sekwencje strzałek, Home/End i Enter w prywatnym pseudoterminalu | `python3 tests/tui_keypad_pty_regression.py`; C++17, ncursesw, terminfo xterm i obsługa PTY. |

Bez odpowiedniej zależności oznacz próbę jako niewykonaną. Wynik
izolowanego okna lub terminala nie zastępuje testu pełnego interfejsu
i technologii asystujących.

## Ograniczenia

Symulator nie zastępuje walidacji sprzętowej. Testy kliniczne, użyteczności i zgodności regulacyjnej wymagają odrębnych protokołów i zatwierdzeń.
