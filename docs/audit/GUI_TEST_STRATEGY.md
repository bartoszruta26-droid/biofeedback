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

## Integracja ciągła (CI)

- C++: format/kompilacja, CTest, sanitizery dla wybranych celów.
- TUI: test modelu, smoke test trybów CLI, test terminala pseudoterminalem.
- Web: node --check, testy klienta, testy komponentów i E2E.
- Android: Gradle assembleDebug, unit tests, instrumented tests na emulatorze.
- API: testy kontraktowe i negatywne testy autoryzacji.
- Pull request: wymagane zielone workflow dotkniętych platform.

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

## Ograniczenia

Symulator nie zastępuje walidacji sprzętowej. Testy kliniczne, użyteczności i zgodności regulacyjnej wymagają odrębnych protokołów i zatwierdzeń.
