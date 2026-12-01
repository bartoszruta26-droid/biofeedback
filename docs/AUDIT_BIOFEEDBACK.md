# Audyt techniczny i funkcjonalny Biofeedback
Data: 2026-12-01. Gałąź: main. Status: otwarty, analiza statyczna etapów I–III.
## Cel i metodologia
Ocena rzeczywistej kompletności, bezpieczeństwa pacjenta, integralności danych, metrologii, architektury i testowalności. Priorytety P0 (krytyczny), P1 (wysoki), P2 (średni), P3 (niski) są wstępne, nie zastępują formalnej analizy ryzyka. Rozróżniamy potwierdzone zachowanie kodu, ryzyko warunkowe i deklaracje dokumentacji. Nie wykonano kompilacji, testów sprzętowych ani klinicznych.
## Materiały źródłowe
- [README](../README.md), blob fc4daab4c279be989b8c1573a83742946ac1c320.
- [Firmware](../hx711_advanced.ino), blob 5b8703cf3cab92950dd3892f5d30e0fc906e0a32.
- [CMake](../CMakeLists.txt), blob 70ae528bd3085f9ac117bd0fdfb6b28db5a264b9 (przegląd częściowy).
- [Kalibracja](HX711_CALIBRATION.md), przegląd dokumentacji.
- [Parser](../src/sensor/ProtocolParser.cpp), blob 87a736020f064371c590dbff19e618af7550501f.
- [Profil](../src/sensor/CalibrationProfile.cpp), blob ddb4fdc04631cda5248af014c7dbe01161d304b0.
- [Adapter](../src/sensor/MeasurementSerialAdapter.cpp), blob 0e2ea9b4990b9b66f129975d2df0c5baf2e6498c.
- [Silnik](../src/measurement/MeasurementEngine.cpp), blob fe386e76ad705c38cd808e2f8f9ffbb92d83b677.
## Architektura
```mermaid
flowchart TD
 A[Tensometr] --> B[HX711]
 B --> C[Arduino Nano]
 C --> D[Serial i parser CRC]
 D --> E[Adapter i silnik pomiarowy]
 E --> F[Analiza i trening]
 E --> G[Gry]
 E --> H[Magazyn i API]
 H --> I[Desktop / TUI / WebUI / Android]
```
Dokumentacja opisuje C++17/Qt5, Raspberry Pi ARM64, Arduino, TUI ncurses, częściową integrację WebUI i Android, magazyn plikowy i opcjonalne AES-256-GCM. MariaDB według README nie ma adaptera. Zakres klientów nie jest równoważny.
## Rejestr ustaleń
| ID | Priorytet | Dowód / status | Ustalenie i zalecenie |
|---|---|---|---|
| BF-001 | P1 | Firmware, potwierdzone | Kalibracja RAM znika po restarcie; oddzielić profil hosta i stan firmware, test restartu. |
| BF-002 | P1 | Ryzyko | RAW nie jest siłą; blokować kliniczne obliczenia bez poprawnej kalibracji. |
| BF-003 | P1 | Brak dowodu | Walidacja metrologiczna niepotwierdzona; wykonać pomiary odniesienia. |
| BF-004 | P1 | README | Niepełna integracja klientów; testy kontraktowe API. |
| BF-005 | P1 | README | Szyfrowanie opcjonalne; ocenić model zagrożeń i konfigurację wdrożeniową. |
| BF-006 | P1 | README | HTTP bez TLS przy zdalnym dostępie; wymaga zabezpieczonej bramy. |
| BF-007 | P2 | README | Brak adaptera MariaDB; nie deklarować gotowości. |
| BF-008 | P2 | README | Nierównoważność klientów; macierz funkcji. |
| BF-009 | P2 | Brak dowodu | 80 SPS nominalne; zmierzyć jitter i utratę próbek. |
| BF-010 | P2 | Brak dowodu | Walidacja gier niepotwierdzona. |
| BF-011 | P2 | README | Licencja nieokreślona według dokumentacji; zweryfikować LICENSE i zależności. |
| BF-012 | P1 | Brak dowodu | Gotowość kliniczna niepotwierdzona; ustalić przeznaczenie i walidację. |
| BF-013 | P1 | Firmware processSerialCommand | TARE używa current_weight bez kontroli świeżości. |
| BF-014 | P1 | Firmware CAL | Kalibracja może użyć starej próbki; wymaga aktualności i stabilności. |
| BF-015 | P1 | Firmware sendForceReadout | FORCE może zwrócić starą wartość po awarii czujnika. |
| BF-016 | P1 | Firmware DataPacket | Brak jawnego statusu awarii w ramce; host musi wykrywać ciszę. |
| BF-017 | P2 | Firmware DataPacket | Brak numeru sekwencyjnego urządzenia; utrata ramek trudna do rozpoznania. |
| BF-018 | P2 | Firmware readHX711Averaged | Parametr samples ignorowany; nazwa myląca. |
| BF-019 | P2 | Firmware processSerialCommand | Bufor obcina nadmiar znaków bez odrzucenia całej komendy. |
| BF-020 | P2 | Firmware setupWatchdog | Komentarz 1 s nie odpowiada ustawieniu WDP3+WDP0 na typowym ATmega328P; sprawdzić konfigurację. |
| BF-021 | P2 | Firmware DATA/CONT | Odpowiedzi tekstowe mogą współistnieć z binarnymi; test demultipleksacji. |
| BF-022 | P1 | Firmware CAL | Brak kontroli nasycenia ADC przed kalibracją. |
| BF-023 | P1 | Firmware + dokumentacja | Ryzyko podwójnego odejmowania zera; potwierdzić semantykę profilu i ścieżkę GUI. |
| BF-024 | P2 | CMake vs README | Pięć dodatkowych gier w konfiguracji: PrecisionCrane, RhythmForce, ForceMaze, BalanceTower, ReactionForce; sprawdzić fabrykę i UI. |
| BF-025 | P2 | ProtocolParser::feed | Bufor wejścia ograniczony do 4096 B, ale kolejka m_frames nie ma widocznego limitu; ryzyko wzrostu pamięci przy braku odbioru. |
| BF-026 | P2 | ProtocolParser::takeFrame | Usuwanie pierwszego elementu wektora może powodować koszt liniowy; rozważyć deque i test obciążenia. |
| BF-027 | P1 | CalibrationProfile::isValidFor | Sprawdza identyfikator, jednostkę, skalę i spójność algebraiczną, ale nie unikatowość fizycznego urządzenia, datę ważności ani zakres metrologiczny; ryzyko zależne od integracji. |
| BF-028 | P2 | CalibrationProfileStore::save | Stała nazwa .tmp i brak jawnego fsync na POSIX; ryzyko współbieżnego zapisu i utraty danych po awarii zasilania. |
| BF-029 | P1 | MeasurementSerialAdapter | Brak timestamp urządzenia zastępowany czasem hosta, bez jawnego oznaczenia pochodzenia w tym adapterze; nie mieszać domen czasu. |
| BF-030 | P1 | MeasurementEngine::ingest | Brak kontroli kolejności, duplikatów i świeżości deviceTimestampMs w tej warstwie; sprawdzić dalsze zabezpieczenia. |
| BF-031 | P1 | MeasurementEngine konstruktor | Błędna konfiguracja zakresu zastępowana szerokim zakresem ±1e12; dla pomiarów klinicznych preferować jawny błąd konfiguracji. |
| BF-032 | P1 | MeasurementEngine::unsubscribe | Callback wyrejestrowujący sam siebie może zakleszczyć się na oczekiwaniu inFlight==0; test z limitem czasu. |
| BF-033 | P1 | MeasurementEngine::ingest | Zwolnienie m_ingestMutex przed callbackami pozwala przy wielu producentach na dostarczenie próbek poza kolejnością; test współbieżności. |
| BF-034 | P2 | MeasurementEngine::ingest | Wyjątki subskrybentów są ignorowane; dodać bezpieczną diagnostykę bez danych pacjenta. |
| BF-035 | P1 | MeasurementEngine::normalizeUnit | Silnik dopuszcza count, kg, N, m, V; wspólny zakres nie rozróżnia wymiarów fizycznych. Zweryfikować kontrakty odbiorców, zakazać mieszania jednostek w analizie siły. |
| BF-036 | P2 | CalibrationMath::medianRaw | Funkcja noexcept kopiuje wektor (alokacja może rzucić); rozważyć zmianę kontraktu i test błędów. |
## Analiza szczegółowa
Firmware: 24-bit signed ADC, 25 impulsów dla kanału A/gain 128, CRC-8 poly 0x07 init 0xFF, 11 B ramki, 115200 8N1. Przy 80 SPS strumień 8800 bit/s (7,64% nominalnej przepustowości). RATE wymaga fizycznego połączenia. Próbki nie są wielokrotnie publikowane w trybie ciągłym. Parser odczytuje little-endian, sprawdza CRC, odzyskuje synchronizację, liczy odrzucone bajty. CRC nie zastępuje uwierzytelnienia ani kontroli świeżości.
Kalibracja: F[N]=(RAW-zero)*abs(scale)*polarity*9.80665/1000 dla skali g/count. Firmware przesyła RAW już po tare; trzeba ustalić jednoznaczny punkt odniesienia. Profil sprawdza wersję, jednostkę g, spójność skali i liczbę próbek. Potrzebna identyfikowalność profilu w każdej sesji, test restartu i wymiany czujnika.
Silnik: ograniczona historia deque, walidacja wartości skończonych, jednostek i źródła, sekwencja hosta, monotoniczny czas przyjęcia, hook zapisu przed publikacją. Sekwencja hosta nie wykrywa sama utraty ramek urządzenia. Hook może blokować akwizycję; zweryfikować budżet czasu i obsługę odmowy zapisu.
## Testy i kryteria odbioru
CMake deklaruje m.in. calibration_profile_regression, protocol_parser_regression, measurement_engine_regression, force_units_regression, biomechanical_parameter_availability_regression, rehabilitation_progression_rules_regression, serial_pty_regression, auth_regression, encryption_regression, api_auth_regression, game_engine_regression, game_factory_regression, training_history_restart_regression, sample_journal_writer_regression. Nie potwierdzono wyników.
- Testy parsera: fragmentacja, szum, CRC, znacznik wewnątrz payloadu, przepełnienie, ograniczenie kolejki.
- Testy czasu: duplikat, restart, rollover 32-bit, zmiana źródła zegara, utrata połączenia.
- Testy kalibracji: zero, obciążenie referencyjne, polaryzacja, nasycenie, restart, podmiana czujnika, awaria zapisu.
- Testy współbieżności: samowyrejestrowanie, kolejność callbacków, wolny odbiorca, odmowa zapisu, przełączenie pacjenta.
- Metrologia: wielopunktowa liniowość, histereza, dryft, szum, powtarzalność, niepewność, rzeczywiste SPS. Kryteria liczbowe ustalić z przeznaczenia i specyfikacji czujnika, nie arbitralnie.
- Gry: wszystkie 15 implementacji, sterowanie, kolizje, czas, limity siły, utrata sygnału, zapis wyników.
- Dane: uprawnienia, szyfrowanie, backup/restore, migracja, retencja, izolacja pacjentów.
## Ramy regulacyjne
Rozważyć MDR 2017/745, ISO 14971, IEC 62304, IEC 62366-1, IEC 60601-1 i -1-2 (jeśli właściwe), IEC 81001-5-1, RODO. Zastosowanie zależy od przeznaczenia i konfiguracji; nie jest to certyfikacja ani opinia prawna.
## Dalsze etapy
1. SerialCommunication i pełny tor MeasurementTab, SampleJournalWriter, AcquisitionSerialDeviceAdapter.
2. Formulas i analiza treningowa, weryfikacja wymiarowa i danych referencyjnych.
3. GameFactory i wszystkie gry; Desktop/TUI.
4. API, WebUI, Android, repozytoria danych i bezpieczeństwo.
5. CI, kompilacja, testy, artefakty ARM64; raport końcowy i plan naprawczy.
Nie zmieniać kodu w trakcie audytu. Aktualizować niniejszy raport, zachowując identyfikatory i dowody. Status pozostaje otwarty.
