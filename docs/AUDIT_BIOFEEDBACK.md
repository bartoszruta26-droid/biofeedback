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

## Aktualizacja: etapy IV–VI (2026-12-01)
Analiza statyczna, bez kompilacji. Źródła: [SerialCommunication](../src/sensor/SerialCommunication.cpp) blob 3bb69b874a1696266313c3ba3a299ba067ed4df8 (fragment początkowy), [SampleJournalWriter](../src/tab/SampleJournalWriter.cpp) blob 88a0d86e52558c98671c1727689e952c13fa6e47 (całość), [formulas](../src/formulas.cpp) blob 54eb22adb830615b7e680313bee9f1ced365da5b (pierwsze ok. 29 tys. znaków z 52 tys.), [GameFactory](../include/games/GameFactory.hpp) blob a784ef208b2a6e83b9d96e1b72d87a5db8942779 (całość).
### Rejestr uzupełniający
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-037 | P1 | SerialCommunication::openPort: POSIX switch obsługuje podzbiór dopuszczonych prędkości, pozostałe stosują B115200; odrzucać nieobsługiwane wartości i raportować faktyczną prędkość. |
| BF-038 | P1 | openPort: nie czyści wszystkich flag wejściowych i lokalnych ani CSIZE; odziedziczone ICRNL/ISTRIP/INLCR mogą zmieniać binarne ramki. Użyć pełnego raw mode i testów PTY. |
| BF-039 | P1 | SampleJournalWriter::flushDurably: fsync tylko UNIX; Windows nie ma jawnego FlushFileBuffers. Zweryfikować gwarancje Qt i wdrożyć odpowiednik. |
| BF-040 | P1 | enqueue/enqueueJson durable czekają bez timeout; wolny lub zablokowany dysk może zatrzymać akwizycję. Zdefiniować budżet czasu i stan awarii. |
| BF-041 | P1 | run: ograniczenie uprawnień tylko nowego pliku; istniejący plik wymaga kontroli ACL/uprawnień i nagłówka. |
| BF-042 | P2 | Kolejka ograniczona liczbą rekordów, nie bajtami; limit rozmiaru rekordu i łącznej pamięci. |
| BF-043 | P1 | formulas: NML=RFD*SD(F)*T/rep ma N², deklaracja bezwymiarowa. |
| BF-044 | P1 | IRI=(RFD/F)*(Tconc/Tecc) ma 1/s, deklaracja bezwymiarowa. |
| BF-045 | P1 | MEI=W/(I*F) ma m/(N*s), deklaracja bezwymiarowa. |
| BF-046 | P1 | ESI=F/T ma N/s, deklaracja bezwymiarowa. |
| BF-047 | P1 | calculateEntropy: brak walidacji numBins i skończoności wejścia; zero lub ujemna liczba przedziałów może skutkować błędną alokacją lub indeksowaniem. Sprawdzić wywołania. |
| BF-048 | P1 | calculateImpulse: akceptuje przerwy aż do 2^31 ms, jeśli sąsiednie rekordy ważne; może całkować przez utracone ramki. Wprowadzić limit przerwy i metrykę pokrycia. |
| BF-049 | P1 | calculateCEI: porównania timestamp bezwzględne nie obsługują rollover mimo poprawnej różnicy modulo. Test granicy UINT32_MAX. |
| BF-050 | P2 | calculatePSE: pętla obejmuje ostatni indeks, dla którego calculateDerivative zwraca zero; nieważne pochodne również zamieniane na zero. Rozróżnić brak danych od zera. |
| BF-051 | P1 | calculateAvgTUT/TotalTUT: brak jawnego isfinite dla obu sił w parze, brak walidacji thresholdFactor i limitu luki; NaN może przejść warunek <=. |
| BF-052 | P1 | calculateWork/PeakPower/Velocity: model Hooke'a szacuje pracę i moc elementu sprężystego, nie mierzy ruchu kończyny. Oznaczyć model i wymagać zwalidowanej sztywności. |
| BF-053 | P1 | calculateCTS: brak walidacji wag i dolnego ograniczenia forceComponent w tej funkcji; możliwy wynik poza zakresem. Sprawdzić wywołania i metadane. |
| BF-054 | P2 | calculateMCI/LBI mogą być ujemne; określić zakres interpretacji, nie zakładać skali 0–1. |
| BF-055 | P2 | GameFactory: 16 klas konkretnych gier, 18 trybów/gałęzi tworzenia (FunctionTrackGame ma 3 tryby). Ujednolicić katalog i README; nie mylić klas z trybami. |
### Wnioski i testy
Dziennik posiada ograniczoną kolejkę, zatrzymanie przy przepełnieniu, zapis grupowy co 8 rekordów i fsync na UNIX, synchronizację katalogu dla nowego pliku. To pozytywne mechanizmy; nie potwierdzają trwałości na wszystkich platformach. Testy: błędna prędkość, odziedziczone flagi termios, pełny dysk, wolny dysk, istniejący plik z nadmiernymi uprawnieniami, restart i częściowy rekord.
Biomechanika: 65 pól w siedmiu grupach. Praca jako suma modułów pracy segmentów (obciążanie i odciążanie), nie praca netto; moc szczytowa jest estymacją modułu mocy sprężyny. Należy odróżniać wynik mierzony, estymowany i niedostępny. Testy analityczne: stała siła, rampa, nieregularne dt, luka, NaN, rollover, brak sztywności, jednostki wszystkich 65 pól, granice wskaźników. Nie potwierdzono jeszcze sposobu użycia metadanych dostępności w dalszej części pliku.
Fabryka: Sin, Tan, Cotangent, Trapezoid, Mixed, Pong, Arkanoid, Flappy, Mario, Galaga, Archer, CarRace, PrecisionCrane, RhythmForce, ForceMaze, BalanceTower, ReactionForce, ScorchedEarth. Korekta rachunku: 18 trybów/gałęzi i 16 klas (w tym FunctionTrackGame); poprzednie BF-024 liczyło 15 gier bez tej klasy. BF-055 należy interpretować według tej korekty. Dostępność w UI i działanie niezweryfikowane.
Następnie: pozostała część formulas.cpp, pełny SerialCommunication, MeasurementTab, trening, GameEngine i poszczególne gry, API i bezpieczeństwo. Raport otwarty, 55 pozycji, bez zmian kodu.

## Etapy VII–VIII: agregacja biomechaniczna i dalszy audyt serial
Źródła: formulas.cpp blob 54eb22adb830615b7e680313bee9f1ced365da5b (pozostała część od ok. 29000 znaków); SerialCommunication.cpp blob 3bb69b874a1696266313c3ba3a299ba067ed4df8 (fragment 18000–39000). Analiza statyczna.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-056 | P1 | calculateSessionParams przekazuje ordered.size() i totalReps do calculateDensity, która mnoży oba argumenty. Gęstość zawyżona n razy. Dla 3x10/120s wynik 0,75 zamiast 0,25 powt./s. |
| BF-057 | P1 | calculateRepParams i calculateAllParams oznaczają R_CE, RFD, PSI, CEI, CV jako Available nawet gdy mianownik jest zerowy i funkcja zwraca zastępcze 0. Ustalać dostępność indywidualnie. I_impulse pojedynczego powtórzenia jest obliczany, ale indeks 8 nie jest oznaczony Available. |
| BF-058 | P2 | F_mean powtórzenia ważone czasem, F_set_mean średnia średnich powtórzeń, F_grand_mean ważona liczbą powtórzeń; jawnie rozróżnić definicje. |
| BF-059 | P1 | calculateSessionParams sortuje po seriesNumber, pomija ujemne przerwy modulo bez odrzucenia nakładania; calculateAllParams analogicznie nie waliduje pełnego zawierania powtórzeń w serii. |
| BF-060 | P1 | TAI wykorzystuje moc trzeciej serii i FI_inter pierwszej/ostatniej; dla >3 serii niespójny zakres. |
| BF-061 | P1 | IRI/ESI/CEI korzystają z rep.peakForce i rep.peakTime bez sprawdzenia zgodności z próbkami; RFD korzysta z rep.startForce. Walidować metadane. |
| BF-062 | P1 | IRI jest heurystyką, nie potwierdzono klinicznej walidacji przewidywania urazów; nie przedstawiać jako zwalidowanego ryzyka. |
| BF-063 | P2 | PSE obliczany z siły, lecz oznaczany RequiresAdditionalSensor; nie eksponować liczby bez statusu. |
| BF-064 | P1 | SerialCommunication::readDataBatch przypisuje tekst FORCE do samples.front() bez dopasowania RAW/TS; przy dodatkowych ramkach ciągłych możliwa błędna korelacja. |
| BF-065 | P1 | Tekstowy fallback FORCE może oznaczyć isValid=true mimo nieudanego parsowania RAW/TS i braku potwierdzonej kalibracji; oddzielić ważność pól i rygorystycznie walidować ramkę. |
| BF-066 | P1 | readDataBatch odświeża aktywność po wysłaniu DATA i dowolnych bajtach, nie tylko poprawnych świeżych próbkach; jeśli watchdog korzysta z tej aktywności, może nie wykryć awarii pomiaru. |
| BF-067 | P2 | identifyArduino(int timeout) nie wykorzystuje argumentu timeout w wywołaniu sendCommand. |
| BF-068 | P1 | openPort publikuje stan i wywołuje callback przed 1500 ms oczekiwania na bootloader; callback może wysłać polecenie przed gotowością lub rozłączyć port, a openPort zwróci true. Rozdzielić connected i ready. |
| BF-069 | P1 | removeDataCallback/removeConnectionCallback usuwa wpis, lecz notify kopiuje callbacki i wywołuje poza blokadą; możliwe wywołanie po wyrejestrowaniu. Ryzyko UAF zależne od przechwytywania i cyklu życia odbiorcy. |
| BF-070 | P2 | autoConnect z maxAttempts<=0 działa bez końca i nie ma jawnego mechanizmu anulowania w tej funkcji. |
| BF-071 | P2 | readData zwraca wyłącznie pierwszą próbkę batch, pozostałe są porzucane; zweryfikować użycie w akwizycji. |
Testy: 1/3/4 serie z różną liczbą powtórzeń, zerowy czas fazy, zerowa siła odniesienia, niezgodne metadane, nakładanie serii, rozbieżne timestamp RAW/FORCE, tekst niekompletny, uszkodzony CRC, cisza czujnika przy aktywnym porcie, callback rozłączający podczas otwarcia, wyrejestrowanie podczas publikacji. Nie wykonano testów. Raport otwarty, 71 pozycji.

## Etapy IX–X: trening i wspólny silnik gier
Źródła: [TrainingTab.cpp](../src/tab/TrainingTab.cpp) blob 326aa85b96e61f608c5078f2cba1d881c430daca (wybrane funkcje, nie całość); [GameEngine.cpp](../src/games/GameEngine.cpp) blob c40c53119bbf6c5e681a48f293d106713fe525e0 oraz [GameEngine.hpp](../include/games/GameEngine.hpp) blob a39f3b382c23318892cf1d8666b9534208f1726a (całość). Analiza statyczna.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-072 | P1 | TrainingTab::resumeTraining nie sprawdza ponownie połączenia ani kalibracji; wymagać świeżego ważnego pomiaru i poprawnego profilu przed wznowieniem. Sprawdzić zabezpieczenia nadrzędne. |
| BF-073 | P1 | setSensorCalibrationReady jedynie przypisuje flagę; utrata kalibracji nie zatrzymuje sesji w tej funkcji. Sprawdzić MainWindow i ścieżkę awarii. |
| BF-074 | P1 | TrainingProgressWidget::getForceColorStatic zwraca zielony dla ratio>=1 bez górnego progu; pasek saturuje na 100%. Rozdzielić cel i bezpieczny limit, wyświetlać przekroczenie. |
| BF-075 | P1 | UI dopuszcza 0–500 N, 20 serii, 50 powtórzeń, 300 s odpoczynku; restoreExecutionCheckpoint dopuszcza 100000 N, 100 serii, 1000 powtórzeń, 86400 s. Ujednolicić walidację, limity sprzętu i indywidualny plan. |
| BF-076 | P1 | onMeasurementSample odrzuca nieważne dane bez unieważnienia m_currentForce; refreshLiveUi wymaga nowych próbek. Ryzyko zamrożenia wskazania; sprawdzić nadrzędny watchdog. |
| BF-077 | P2 | enqueueMeasurementSample dodaje size()+1 do licznika utraty, ale nową próbkę zachowuje. Zawyżenie o 1 przy każdym przepełnieniu. |
| BF-078 | P1 | drainMeasurementSamples resetuje detektor i loguje utratę, po czym kontynuuje sesję; brak jawnego oznaczenia jakości całej sesji w tej funkcji. |
| BF-079 | P2 | onTimerTick zapisuje checkpoint przy aktywnej sesji i dodatkowo co 5 sekund; potencjalnie podwójny zapis i obciążenie GUI. |
| BF-080 | P2 | TrainingProgressWidget przechowuje tylko wartości, wykres rozkłada je równomiernie według indeksu mimo koalescencji GUI; nie jest to wierna oś czasu. |
| BF-081 | P1 | onMeasurementSample stosuje abs(sample.value); dopuszczalne dla jawnie zdefiniowanego pomiaru modułu, ale ukrywa zmianę kierunku i potencjalną błędną polaryzację. |
| BF-082 | P1 | GameEngine::handleSensorInput przyjmuje wyłącznie double, bez timestamp, jednostki, statusu i limitu świeżości; gameLoop nie ma watchdog sygnału. Ryzyko kontynuowania gry na ostatnim sterowaniu, zależne od klasy pochodnej i nadzoru. |
| BF-083 | P1 | handleSensorInput na GUI wywołuje handleInput także podczas pauzy i po stop; brak warunku stanu w klasie bazowej. Test wszystkich klas. |
| BF-084 | P1 | Mailbox zapisuje wartość przed odczytem generacji; stop/reset może przepleść się z publikacją starej próbki, która zostanie przypisana nowej generacji. Wymaga testu współbieżności i spójnego pakietu z identyfikatorem sesji. |
| BF-085 | P2 | gameLoop ogranicza deltaTime do 0,1 s i odrzuca nadmiar czasu, ale getGameStats liczy rzeczywisty czas monotoniczny; wynik i czas symulacji rozchodzą się przy zawieszeniu GUI. |
| BF-086 | P2 | handleSensorInput ignoruje bool zwracany przez handleInput; brak metryki odrzuconych wejść przez konkretną grę. |
| BF-087 | P2 | reset ustawia m_score bez setScore, więc odbiorcy scoreChanged nie otrzymują jawnego resetu wyniku. |
| BF-088 | P2 | GameEngine::~GameEngine wywołuje stop emitujące gameEnded podczas destrukcji; sprawdzić reentrancję i odbiorców odwołujących się do zniszczonej klasy pochodnej. |
Pozytywne: 18 trybów obecnych w selektorze TrainingTab; kontrola N i ważności próbki, kalibracja przed startem, ograniczona kolejka 64, batch 16, diagnostyka p50/p95/p99, checkpoint z walidacją przed zmianą stanu, monotoniczny zegar, stały krok symulacji 1/240 s, limit 24 kroków, saturacja punktacji, QPointer i koalescencja wejścia. Nie potwierdzono działania wykonawczego. Testy: odłączenie podczas pauzy, utrata kalibracji, przekroczenie celu i limitu, kolejka 65 próbek, przełączenie sesji podczas publikacji, odzyskanie planu poza zakresem, pauza z wejściem, zawieszenie GUI, reset wyniku i destrukcja. Następnie: detektor powtórzeń, progresja rehabilitacyjna, indywidualne gry, reszta TrainingTab. Raport otwarty, 88 pozycji. Bez zmian kodu.

## Etapy XI–XII: detektor powtórzeń i gry śledzenia funkcji
Źródła: RepetitionDetector.cpp blob 456818d2faaa31bfa6ca9a94778e35f441ee7d4f i RepetitionDetector.hpp blob 60beebe3d094958b05a8e2c364e1a2f464390b13 (całość); SinGame.cpp blob 4dbc26294d34de45e52f1e547f38e7f145285c3f i TanGame.cpp blob 7f414d7074ac9f6df234c71ad9c91ba9e7cc8675 (fragmenty obejmujące inicjalizację, wejście, adaptację, update i renderInterpolated). Analiza statyczna.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-089 | P1 | Konstruktor RepetitionDetector nie waliduje minimumActivationN; NaN/Inf lub ujemna wartość mogą uniemożliwić detekcję lub dopuścić zerowy próg. Walidować również zakres activationRatio. |
| BF-090 | P1 | reset ustawia waitingForRelease=false; pierwsza wysoka próbka rozpoczyna powtórzenie bez potwierdzenia stanu spoczynku. Dotyczy m.in. resetu kolejki BF-078. |
| BF-091 | P1 | restore ufa areaForceMs bez ponownego całkowania próbek; błędna całka zmienia średnią siłę. |
| BF-092 | P1 | restore sprawdza zakres peakTimestampMs, lecz nie zgodność czasu z próbką maksymalną. |
| BF-093 | P1 | restore sprawdza rosnące offsety, lecz nie maximumSampleGapMs. |
| BF-094 | P2 | restore noexcept wykonuje kopiowanie wektora, które może rzucić bad_alloc i zakończyć proces. |
| BF-095 | P1 | summarizeSeries zalicza peakForceN>=targetForceN bez górnej granicy ani wymaganego czasu utrzymania; metryka nie jest dowodem bezpiecznego wykonania. |
| BF-096 | P2 | summarizeSeries nie waliduje skończoności siły i spójności czasu; wadliwy rekord może skazić statystyki. |
| BF-097 | P1 | SinGame i TanGame updateAutomaticDifficulty dodają dt do m_accuracyWindowSeconds; TanGame::update dodaje dt również przed wywołaniem, zatem mianownik podwójny przy auto. Maksymalna dokładność ok. 50%, próg awansu 90% nieosiągalny, okno 12 s trwa ok. 6 s. SinGame nie ma tego podwójnego dodawania. |
| BF-098 | P1 | Obie gry liczą wiek wejścia w czasie symulacji ograniczanym przez GameEngine, nie monotonicznym czasie rzeczywistym; po zawieszeniu GUI timeout 350 ms może być opóźniony. |
| BF-099 | P2 | TanGame renderInterpolated interpoluje liniowo fazę zawijaną przez remainder; na granicy ±pi może pokazać skok po długim łuku. Użyć najkrótszej różnicy kątowej. |
| BF-100 | P1 | SinGame waveformValue tryby piłokształtny i impulsowy mają nieciągłości celu; brak jawnego limitu tempa zmiany celu. Wymaga oceny protokołu rehabilitacyjnego, nie zakładać że każdy skok jest niebezpieczny. |
| BF-101 | P2 | initialize obu gier wymusza poziom 1; ustawienie poziomu przed startem może zostać utracone. Sprawdzić kolejność konfiguracji. |
| BF-102 | P1 | SinGame onSensorDataReceived wywołuje normalizeForceValue bez ścieżki kolejki GameEngine i bez jawnej jednostki; ryzyko wyścigu i mieszania N z procentami, zależne od podłączenia callbacku. |
| BF-103 | P2 | Obie gry liczą czas w celu względem czasu symulacji obejmującego brak sygnału; rozdzielić pokrycie danych i dokładność w ważnych próbkach. |
Testy zalecane: reset przy utrzymanym skurczu, odzyskanie z błędną całką i czasem szczytu, luka 101 ms, rollover, niepoprawne progi, 100% trafień TanGame przez 12 s, zatrzymanie GUI, zawinięcie fazy, zmiana trybu i jednostki wejścia. Nie wykonano testów ani kompilacji. Raport otwarty, 103 pozycje.

## Etapy XIII–XIV: FunctionTrack, Pong i Arkanoid
Źródła (pełne pliki): [FunctionTrackGame.cpp](../src/games/FunctionTrackGame.cpp) blob 9d92abec83c193c3253320dbdd10875ffab98ed1; [PongGame.cpp](../src/games/PongGame.cpp) blob ebf5b10a257a026c2dc3a35a2c2a7ccadaf17605; [ArkanoidGame.cpp](../src/games/ArkanoidGame.cpp) blob f5846ad46a3cafed43c386fd6195cc1bc0b464b6. Analiza statyczna.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-104 | P1 | FunctionTrackGame::targetAt: smoothClamp dzieli przez tanh(1.35), ale argument tangentLike przekracza 1; wartość może osiągać ok. 1.144. Przy amplitudzie 0.48h cel może wyjść poza ekran (ok. -0.049h lub 1.049h). Ograniczyć cel do osiągalnego zakresu. |
| BF-105 | P2 | setTrackWidth zapisuje m_trackWidth, lecz każdy z trzech trybów zastępuje selectedWidth wartością dedykowaną; setter ogólny nie zmienia toru. Ujednolicić kontrakt. |
| BF-106 | P1 | FunctionTrackGame::update liczy wiek wejścia w czasie symulacji i przesuwa cel mimo braku danych; analogiczne do BF-098. Zegar monotoniczny i stan pauzy. |
| BF-107 | P2 | FunctionTrackGame::render stale opisuje pasmo jako szerokie mimo zależności tolerancji od poziomu (22–10% wysokości). Wyświetlać rzeczywistą tolerancję. |
| BF-108 | P1 | PongGame::onSensorDataReceived przekazuje calibratedValue bez jednostki do acceptForcePercent; omija kolejkę GameEngine. Ryzyko pomylenia N z procentami i wyścigu zależne od podłączenia. |
| BF-109 | P2 | PongGame::checkCollisions sprawdza impactY tylko między top i bottom paletki, ignorując promień piłki przy krawędzi. Możliwe wizualne przenikanie; test kontaktów narożnych. |
| BF-110 | P2 | PongGame::setDifficultyLevel zeruje wynik i restartuje piłkę także w trakcie meczu. Ustalić semantykę zmiany trudności i historii. |
| BF-111 | P1 | ArkanoidGame::handleInput/updatePhysicsStep nie kontrolują wieku próbki; gra kontynuuje na ostatnim sterowaniu, nawet po rozłączeniu (render tylko ostrzega, jeśli wskaźnik portu istnieje). |
| BF-112 | P2 | ArkanoidGame::resizeEvent ogranicza współrzędną środka paletki jak lewą krawędź, następnie odejmuje połowę szerokości. Może chwilowo wyjść poza planszę; dla małych okien górna granica qBound może być mniejsza od dolnej. |
| BF-113 | P2 | ArkanoidGame::buildLevel zwraca pustą planszę dla wysokości <=120, ale update nadal prowadzi rozgrywkę. Wymaga minimalnego rozmiaru lub pauzy. |
| BF-114 | P2 | ArkanoidGame::resizeEvent resetuje m_ballSpeed do bazowej trudności, tracąc wzrost prędkości z advanceLevel przy następnym resecie piłki. |
| BF-115 | P2 | ArkanoidGame::updatePhysicsStep oblicza bounds przed korektą po odbiciu od paletki; test cegieł używa starego prostokąta. Ryzyko przy małej planszy; przeliczać po korekcie. |
Pozytywne: FunctionTrackGame stosuje płynne przejścia między funkcjami i interpolację kołową fazy; Pong używa QElapsedTimer z progiem 350 ms i zamraża fizykę bez świeżego sygnału, co stanowi wzorzec dla pozostałych gier (nie zastępuje kontroli czasu akwizycji); Arkanoid ma ograniczony krok fizyki, ograniczony ślad piłki, progresję poziomów i detekcję kolizji.
Testy: ekstremalna amplituda 0.48, wszystkie tryby i setTrackWidth, przerwa sygnału i zawieszenie GUI, wejście N vs procenty, narożniki paletki, zmiana trudności, resize małego okna, rozłączenie Arkanoid podczas gry, zachowanie prędkości po resize. Testów nie uruchomiono. Etap XIV częściowy: Flappy i Mario pozostają do sprawdzenia. Raport otwarty, 115 pozycji. Bez zmian kodu.

## Etap XV: Flappy Bird i Mario Run
Źródła: [FlappyBirdGame.cpp](../src/games/FlappyBirdGame.cpp) blob f23c2d059087054817bb88c74b11ba854d4d3fbd (wybrane funkcje inicjalizacji, wejścia, fizyki i renderowania); [MarioGame.cpp](../src/games/MarioGame.cpp) blob fb56c3495f68921e2ef9440820bc00f0671358a7 (wybrane funkcje fizyki, wejścia, progresji i renderowania). Analiza statyczna.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-116 | P1 | FlappyBirdGame::update nie sprawdza świeżości sygnału; grawitacja i przeszkody działają mimo braku nowych próbek. Wspólny watchdog BF-082, test utraty sygnału. |
| BF-117 | P2 | initialize wymusza poziom 1 i prędkość 1.0; konfiguracja przed startem jest tracona. |
| BF-118 | P2 | handleInput zapisuje tylko bool flapRequested, updateBird korzysta z bieżącej m_currentForce, nie wartości z chwili zbocza. Kolejna próbka przed krokiem fizyki zmienia siłę impulsu. Zapisać wartość wraz ze zdarzeniem. |
| BF-119 | P1 | initialize ustawia m_wasFlapping=false; pierwsza wysoka próbka może wywołać impuls bez uprzedniego zwolnienia. Wymagać uzbrojenia po stanie spoczynku. |
| BF-120 | P2 | setDifficultyLevel zeruje wynik i liczbę przeszkód bez usuwania istniejących przeszkód; niespójna semantyka zmiany poziomu w trakcie sesji. |
| BF-121 | P1 | MarioGame::update/updatePlayer nie kontrolują wieku wejścia; isCharging może utrzymywać się i zwiększać chargeLevel mimo utraty sygnału. Anulować ładowanie przy utracie danych, bez syntetycznego skoku. |
| BF-122 | P1 | MarioGame::handleInput nie sprawdza isRunning ani pauzy; może modyfikować stan postaci poza aktywną sesją (powiązane BF-083). |
| BF-123 | P2 | resetLevel ustawia interwał 2.0 s, increaseDifficulty na poziomie 2 ustawia 2.52 s, czyli przeszkody pojawiają się rzadziej mimo deklarowanej progresji. |
| BF-124 | P2 | updateCollectibles przesuwa obiekty z PLAYER_SPEED bez współczynnika width/640 stosowanego przez przeszkody, wrogów i świat. Niespójność względnego ruchu poza nominalną szerokością. |
| BF-125 | P2 | updateObstacles przyznaje punkty za minięcie przeszkody bez sprawdzenia wcześniejszego zderzenia; wynik gry nie jest miarą poprawnego wykonania skurczu. Rozdzielić metryki. |
| BF-126 | P2 | update wywołuje updateEnemies po updateObstacles bez ponownego isRunning; po zakończeniu gry może jeszcze modyfikować scenę lub wynik. |
| BF-127 | P2 | renderInterpolated dopasowuje obiekty według indeksu i liczebności, nie tożsamości; przy jednoczesnym usunięciu i dodaniu obiektu możliwa interpolacja różnych obiektów. Dotyczy obu gier. |
Pozytywne: histereza Flappy 12/8% i Mario 30/20% (w przybliżeniu), ograniczenie dt, dyskretne impulsy Flappy, ładowanie i zwolnienie Mario, interpolacja renderowania. Testy: utrata sygnału podczas skurczu, start z utrzymanym naciskiem, szybkie zbocza, zmiana trudności, szerokości 320/640/1280, zakończenie gry w kolizji, wymiana obiektów w jednym kroku. Testów nie uruchomiono. Raport otwarty, 127 pozycji. Bez zmian kodu.

## Etap XVI — Galaga, Archer, Car Race, Scorched Earth
Analiza statyczna funkcji initialize, handleInput i update. Źródła: GalagaGame.cpp 5f030b4b8cc4c108207491bd221940846fb0a6bf; ArcherGame.cpp 8cf9b1dd83cd94a02992e8a73b3906bb8edcce5e; CarRaceGame.cpp d4d808d74f363349a95780a8cc48600baf77ab4d; ScorchedEarthGame.cpp 9f55c4d3cd4bb0f090e1badc2e2e87b19096b6e0 (src/games).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-128 | P1 | Galaga update mierzy wiek wejścia czasem symulacji, nie monotonicznym czasem akwizycji. Powiązane BF-098. |
| BF-129 | P1 | Galaga po utracie sygnału blokuje strzały i ruch gracza, ale przeciwnicy nadal atakują. Pauza bez kar za awarię. |
| BF-130 | P1 | Galaga gest specjalny zaczyna się przy 95% wejścia i kończy przy <=30%; brak jawnego indywidualnego limitu wysiłku w tej funkcji. Zweryfikować normalizację i umożliwić alternatywny gest. |
| BF-131 | P2 | Galaga filtr 0.45 na próbkę zależy od częstotliwości próbkowania; zastosować stałą czasową. |
| BF-132 | P2 | Archer wykrywa trafienie w punkcie pośrednim odcinka, lecz punktację liczy z końcowej pozycji strzały. Zapisać punkt kontaktu. |
| BF-133 | P1 | Archer zatrzymuje automatyczne strzały po 350 ms, lecz cel i istniejące strzały nadal się poruszają. Rozdzielić pauzę awaryjną od normalnego zakończenia. |
| BF-134 | P1 | CarRace m_inputAge kontroluje tylko aktywny gest boost; dystans, punktacja, przeszkody i kolizje postępują bez sygnału. |
| BF-135 | P1 | CarRace gest boost >=95% przez 0.25–1.2 s, zwolnienie <=60%; wymaga indywidualnej oceny dopuszczalnego wysiłku i alternatywy, nie jest dowodem przekroczenia MVC. |
| BF-136 | P2 | CarRace filtr 0.65 na próbkę zależy od częstotliwości akwizycji. |
| BF-137 | P2 | CarRace prędkość przeszkód uwzględnia boost 1.35, lecz dystans i punkty dystansu używają prędkości bazowej. Ustalić kontrakt metryki. |
| BF-138 | P1 | ScorchedEarth blokuje nowe strzały gracza przy nieświeżym sygnale, ale symulacja i tura przeciwnika nadal działają. Wspólna pauza awaryjna. |
| BF-139 | P2 | ScorchedEarth testuje trajektorię z członem 0.5*a*dt², lecz końcową pozycję zapisuje przez zaktualizowaną prędkość (a*dt²). Niespójność ścieżki kolizji i integracji. |
Testy zalecane: przerwa akwizycji podczas każdej gry, zawieszenie GUI, gesty na granicach progów, zmiana SPS, trafienie pośrednie Archer, boost i dystans, zgodność końca trajektorii ScorchedEarth. Nie wykonano testów ani kompilacji. Ustalenia P1 dotyczą ryzyka i lokalnego kodu; działanie nadrzędnych zabezpieczeń wymaga weryfikacji. Raport otwarty: 139 pozycji.

## Etapy XVII–XVIII — pięć gier specjalistycznych
Przegląd handleInput i update: PrecisionCraneGame.cpp 760c011dfb37e4cdac01c8d8d9792665ceb16189; RhythmForceGame.cpp cded0086b3b81eab358f8d1015c169406e89990e; ForceMazeGame.cpp d46a220cd5834193f8b688680310799a87810a6f; BalanceTowerGame.cpp 669d584f8b570a41acd7bb5765646154a34e9a9b; ReactionForceGame.cpp 8c51de2ca3b9311931edff03d5bda720a6528050.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-140 | P1 | PrecisionCrane update po timeout nadal zwiększa obstacleClock, wywołuje processObstacleCollision przy podpiętym ładunku i symuluje kołysanie. Wymaga pauzy całej mechaniki. |
| BF-141 | P1 | PrecisionCrane handleInput natychmiast przywraca sterowanie po timeout, bez neutralnego uzbrojenia w tej funkcji. |
| BF-142 | P1 | PrecisionCrane komentarz deklaruje 0–100 N, pozostałe gry interpretują 0–100 jako procent. Zweryfikować centralny kontrakt i indywidualną normalizację. |
| BF-143 | P2 | Model wahadła PrecisionCrane uzależnia częstość własną od masy; dla idealnego wahadła g/L nie zależy od masy. Oznaczyć jako model gry, nie pomiar fizyczny. |
| BF-144 | P1 | RhythmForce update odracza wygaśnięcie nuty przy aktywnym impulsie bez jawnego maksymalnego czasu w tej ścieżce; długi skurcz może blokować postęp. |
| BF-145 | P1 | RhythmForce po neutralnym uzbrojeniu wymaga świeżości, ale update zwiększa songTime także gdy awaitingNeutral pozostaje true po powrocie wysokiej próbki. Zweryfikować hasFreshSignal i testować ponowne uzbrojenie. |
| BF-146 | P1 | ForceMaze neutralna strefa zatrzymuje zmianę celu, nie ruch do poprzedniego celu; komunikat o braku dryfu wymaga doprecyzowania. |
| BF-147 | P1 | BalanceTower gest >0.85 s nie ma górnej granicy w handleInput; długie utrzymywanie >=82% zakresu może skutkować zmianą osi. Wprowadzić limit czasu i indywidualny zakres. |
| BF-148 | P1 | BalanceTower i ForceMaze używają czasu symulacji do kontroli świeżości. |
| BF-149 | P1 | ReactionForce komentarz deklaruje rzeczywisty czas, ale GameEngine przekazuje ograniczony krok symulacji; m_inputAge += deltaTime nie jest zegarem akwizycji. |
| BF-150 | P1 | ReactionForce czas reakcji m_reactionAtOnset=m_phaseTime pochodzi z symulacji, bez czasu prezentacji bodźca i akwizycji; nie traktować jako zwalidowanego pomiaru psychomotorycznego. |
| BF-151 | P2 | RhythmForce i ReactionForce czas impulsu jest liczony w krokach symulacji, nie z timestamp próbek. |
Pozytywne: ForceMaze, BalanceTower, RhythmForce i ReactionForce mają mechanizmy zatrzymania postępu po timeout i neutralnego uzbrojenia. ReactionForce dodatkowo ogranicza czas impulsu. Wszystkie 18 trybów objęto co najmniej częściowym przeglądem. Testy: utrata sygnału, zawieszenie GUI, ponowne uzbrojenie, długi impuls, normalizacja N/% i niezależny pomiar czasu reakcji. Bez testów wykonawczych. Raport otwarty, 151 pozycji.

## Etapy XIX–XX — progresja rehabilitacyjna i wstępny audyt bezpieczeństwa danych
Źródła: include/rehabilitation/ProgressionRules.hpp 3c0b4634e8b06acd9708105e6fa1a86ba1335d10 (całość), tests/rehabilitation_progression_rules_regression.cpp dd030c81f882dcc1b77d39d69e8700cacf970ebf (całość), src/data/JsonResourceRepository.cpp 71f8095bcb21bf6b136388ae5af43cf6e42e250a, src/data/Encryption.cpp d5b03750b2e591be95f4acf591aaff051f462b67, src/core/Authentication.cpp 1181e54f3c8b889cc5bc09f96925c6b213a779c6 (fragmenty).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-152 | P1 | ProgressionRules sprawdza poprawność polityki przed redFlag/adverseEvent; błędna polityka maskuje komunikat o czerwonej fladze. Priorytet alarmu niezależny od konfiguracji. |
| BF-153 | P1 | movementQualityAcceptable=false zwraca Hold przed sprawdzeniem nasilenia bólu; może maskować potrzebę RegressionReview. |
| BF-154 | P1 | painBefore nie podlega maximumPermittedPain; możliwa sugestia progresji przy wysokim bólu przed sesją, jeśli pozostałe kryteria spełnione. Ustalić kliniczny kontrakt, nie zakładać uniwersalnego progu. |
| BF-155 | P1 | consecutiveQualifyingSessions+1 może przepełnić int przy INT_MAX; ograniczyć lub porównywać bez dodawania. |
| BF-156 | P1 | Dane bólu po 24h nie zawierają czasu obserwacji w SessionEvidence; reguła nie weryfikuje odstępu. Sprawdzić warstwę usług. |
| BF-157 | P1 | clinicianMayApprove przyjmuje dwa bool i assessment bez tożsamości, wersji lub związku z sesją; jawnie deleguje to do usługi. Zweryfikować trwałe przypisanie i autoryzację, nie uznawać za potwierdzone obejście. |
| BF-158 | P2 | Test progresji oparty na assert; przy NDEBUG asercje znikają. Sprawdzić konfigurację CI i wymusić aktywne testy. |
| BF-159 | P1 | JsonResourceRepository list ładuje całą kolekcję bez paginacji, limit 16 MiB dotyczy pojedynczego rekordu. Ryzyko wyczerpania pamięci. |
| BF-160 | P1 | QMutex chroni instancję repozytorium, nie współbieżne procesy; wersjonowanie read-check-write może utracić aktualizację przy wspólnym katalogu. Test dwóch instancji. |
| BF-161 | P2 | update version+1 bez kontroli INT_MAX; zabezpieczyć zakres. |
| BF-162 | P1 | AES-GCM używa SHA256 materiału klucza o długości >=32 bajtów; sama długość nie gwarantuje entropii. Zweryfikować pochodzenie kluczy, KDF dla haseł i rotację. |
| BF-163 | P1 | Widoczne wywołania AES-GCM nie przekazują AAD wiążącego rekord z kolekcją i identyfikatorem; zweryfikować walidację kontekstu w readRecord i ochronę przed podmianą/rollbackiem. |
| BF-164 | P2 | Encryption::logMessage kończy działanie gdy konsola wyłączona, zanim pobierze callback błędu; powiadomienia zależą od ustawienia konsoli. |
| BF-165 | P2 | Authentication stosuje własne extractJsonStringField oparte na find zamiast parsera strukturalnego; brak rozpoznania zagnieżdżeń i typów. Zweryfikować ścieżkę użycia i zastąpić parserem JSON. |
| BF-166 | P2 | escapeJsonString nie koduje wszystkich znaków kontrolnych U+0000–001F, unescape nie obsługuje Unicode escape. Test zgodności JSON. |
Pozytywne: wymagana jawna zgoda klinicysty w regule, brak progresji przy brakujących danych, kontrola bólu po 24h, AES-256-GCM z RAND_bytes i weryfikacją tagu, UUID i optymistyczne wersjonowanie, QSaveFile. Nie wykonano testów, audytu penetracyjnego ani walidacji klinicznej. Etap bezpieczeństwa częściowy; Desktop/TUI i API pozostają otwarte. 166 pozycji.

## Etap XXI — API i klient natywny
Źródła: src/api/HttpApiServer.cpp b91a90f840f4f49fbec073539b9884e57bd92ae3 (fragmenty), src/api/HttpApiClient.cpp 29149cf867ec1b326b6450e8547e9904561f48d0 (fragmenty), src/api/main.cpp 5c37a394aaec46e1f6f5cf25f6c2922c5a0c2b23 (całość).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-167 | P1 | handleConnection wykonuje readAll przed kontrolą rozmiaru; limit deklarowanego Content-Length nie ogranicza faktycznie odebranych nadmiarowych bajtów. Ograniczyć bufor i liczbę aktywnych połączeń. |
| BF-168 | P2 | Content-Type sprawdzany przez prefiks application/json, akceptuje także nieprawidłowe rozszerzenia typu. Parsować media type. |
| BF-169 | P1 | Limit logowania według adresu IP na loopback współdzielony przez wszystkich klientów; pięć nieudanych prób może blokować innych użytkowników. Rozważyć limity wielowymiarowe. |
| BF-170 | P1 | Każde logowanie synchronicznie wczytuje konta i weryfikuje hasło w obsłudze readyRead; potencjalne blokowanie pętli zdarzeń. Zmierzyć opóźnienia pod obciążeniem. |
| BF-171 | P1 | Serwer dopuszcza dowolny port origin localhost; ograniczyć do jawnie zaufanych originów. Nie jest to dowód obejścia uwierzytelniania. |
| BF-172 | P2 | Status API zawsze ready nawet gdy shared_data_ready=false; rozdzielić liveness i readiness. |
| BF-173 | P2 | main deklaruje wersję 0.2.0, status API 0.3.0; wspólne źródło wersji. |
| BF-174 | P1 | HttpApiClient::request używa zagnieżdżonej pętli QEventLoop; ryzyko reentrancji i zmiany stanu sesji podczas żądania. |
| BF-175 | P1 | Klient readAll bez jawnego limitu rozmiaru odpowiedzi; ograniczyć odbiór i parsowanie. |
| BF-176 | P2 | Klient waliduje token przez QChar::isDigit, serwer wyłącznie ASCII; ujednolicić kontrakt. |
| BF-177 | P1 | logout ignoruje wynik żądania i usuwa lokalny token; przy awarii sieci sesja serwerowa może pozostać aktywna do wygaśnięcia. Sygnalizować brak potwierdzenia. |
| BF-178 | P2 | Klient ogranicza kolekcje do sześciu, repozytorium obsługuje dwanaście; brak parytetu rehabilitacyjnego, sprawdzić routing. |
Pozytywne: domyślny bind loopback, HTTPS wymagany przez klienta poza loopback, losowe 256-bitowe tokeny, 30-minutowa ważność, odrzucanie Transfer-Encoding i powtórzonych istotnych nagłówków, timeout połączenia, jawny opt-in sprzętu, fail-closed magazynu danych. Testy nieuruchomione. Raport otwarty: 178 pozycji.

## Etap XXII — TUI, integracja Desktop i konfiguracja testów
Źródła: src/tui/main.cpp a427ec205f1b814163735e33921b3b1d2957d99d (fragmenty), src/tui/TuiModel.cpp 7ed5d1703a68de928f235f7d18cf744c79e145ac (całość), src/gui/MainWindow.cpp e2ec95899093eeea984f2ff057a628b3d382f0be (wybrane linie), CMakeLists.txt 70ae528bd3085f9ac117bd0fdfb6b28db5a264b9 (fragmenty).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-179 | P1 | saveMeasurementSession czyści bufor przed POST, przy błędzie zastępuje go poprzednim snapshotem; nowe próbki odebrane w trakcie POST mogą zostać utracone. Użyć kolejki trwałej i atomowego potwierdzenia. |
| BF-180 | P1 | Przy błędzie zapisu pomiaru nie przywraca measurementStartedAt; ponowny zapis może otrzymać błędny czas rozpoczęcia. |
| BF-181 | P1 | Zapis pomiaru i treningu pobiera selectedPatientId w chwili zapisu, nie z niezmiennego kontekstu sesji; zweryfikować możliwość zmiany pacjenta podczas sesji. |
| BF-182 | P1 | Zapis training-sessions i training-results to dwa niezależne POST; błąd drugiego nie uniemożliwia oznaczenia sesji jako zapisanej. Wymaga transakcji lub trwałego mechanizmu ponowienia. |
| BF-183 | P1 | Bufor pomiarów po 100000 próbek przestaje przyjmować kolejne, podczas gdy liczniki i trening nadal postępują. Jawnie oznaczać niekompletność, segmentować zapis. |
| BF-184 | P1 | Nieprawidłowa próbka powoduje return przed RepetitionDetector::process; detektor nie otrzymuje jawnego sygnału invalid. Sprawdzić reakcję na krótkie przerwy i zerwanie skurczu. |
| BF-185 | P2 | Lista pacjentów pobierana raz po logowaniu w pokazanej ścieżce; zweryfikować odświeżanie i usunięcie nieaktualnych identyfikatorów. |
| BF-186 | P1 | POST bez widocznego klucza idempotencji; utrata odpowiedzi po zapisie może prowadzić do duplikacji przy ponowieniu. |
| BF-187 | P2 | CMake zabezpiecza asercje przez -UNDEBUG wyłącznie dla GNU/Clang, Release i bezpośrednich targetów kończących się regression. Zweryfikować RelWithDebInfo i targety podkatalogów. Doprecyzowanie BF-158, nie niezależny błąd. |
Pozytywne: TUI ma siedem ekranów, wspólny silnik pomiarowy, konwersję kg na N, ograniczony bufor i integrację API. Desktop sprawdza profil kalibracji przed uruchomieniem gry. CMake zachowuje asercje w Release dla wskazanych targetów. Testy nieuruchomione. Raport 187 pozycji (w tym doprecyzowanie BF-158); Android/WebUI pozostają otwarte.

## Etap XXIII — WebUI i Android
Źródła: platforms/webui/api-client.js 213846dcc1222f296722a1aa28626bbf1b34a9e7 (całość), platforms/webui/app.js a0add3a132e197618365b40f8ccbe9973d0f9a9c (fragmenty), platforms/android/app/src/main/java/pl/biofeedback/app/ApiClient.kt 1a2f7ba310227efa379fc193cda91d38025b297a (całość), platforms/android/README.md 4a235f83729a1d0adbc279c9ef7a781b0b32b3a4 (dokumentacja).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-188 | P1 | WebUI config.baseUrl nie waliduje schematu ani originu; jawna konfiguracja HTTP poza loopback może narazić dane i token. Wymusić HTTPS poza loopback i zaufany origin. |
| BF-189 | P1 | WebUI publiczne request przyjmuje dowolną ścieżkę, token dołączany automatycznie; ograniczyć do zaufanego API i jawnych endpointów. |
| BF-190 | P1 | WebUI response.text oraz Android readText bez limitu odpowiedzi; wspólna przyczyna BF-175. |
| BF-191 | P1 | WebUI parsuje JSON przed obsługą 401, więc niepoprawny JSON przy 401 nie usuwa tokenu. Analogicznie Android JSONObject(raw). |
| BF-192 | P1 | WebUI refreshPatients/Measurements/Training nie weryfikują generacji sesji po await; odpowiedź sprzed logout może ponownie zapełnić DOM po clearResourceViews. Anulować żądania i sprawdzać generację. |
| BF-193 | P2 | WebUI Promise.all czterech kolekcji powoduje brak aktualizacji wszystkich przy pojedynczej awarii. Oddzielić statusy. |
| BF-194 | P1 | WebUI subscribe otwiera WS bez mechanizmu uwierzytelnienia i dopuszcza ws; serwer obecnie deklaruje brak WebSocket, więc jest to ryzyko przyszłej integracji, nie potwierdzony wyciek. |
| BF-195 | P1 | Android login nie usuwa poprzedniego tokenu przed próbą logowania; po błędzie może pozostać poprzednia sesja. |
| BF-196 | P1 | Android request ustawia accessToken=null przy 401 bez sprawdzenia generacji; spóźniona odpowiedź może usunąć token nowej sesji. |
| BF-197 | P2 | Android sprawdza jedynie prefiks https://, bez walidacji hosta, userinfo, query i fragmentu. Użyć strukturalnej walidacji URL. |
| BF-198 | P2 | Android connectTimeout/readTimeout nie stanowią całkowitego deadline żądania; wprowadzić limit całkowity i anulowanie. |
| BF-199 | P2 | Android README potwierdza brak akwizycji i bezpośredniej obsługi USB/Bluetooth; funkcje archiwalne nie są równoważne pełnej aplikacji. Weryfikacja UI pozostaje otwarta. |
Pozytywne: token w pamięci, WebUI textContent zamiast innerHTML w analizowanych widokach, timeout AbortController, walidacja tokenu ASCII, Android wymaga HTTPS. Nie wykonano testów przeglądarkowych ani kompilacji Androida. Raport 199 pozycji, część to wspólne przyczyny lub hipotezy. Historyczny audyt docs/INTEGRATION_AUDIT_2026-11-07.md dokumentuje CI dla dawnego SHA, nie bieżącego main.

## Etap XXIV — CI, kompilacja i dystrybucja
Przejrzano .github/workflows/android-ui.yml, webui-api-client.yml, raspberry-pi-trixie-arm64.yml, desktop-gui-build.yml, arduino-nano.yml, pico-firmware.yml oraz początek CMakeLists.txt.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-200 | P2 | Android workflow wykonuje assembleDebug, bez testów jednostkowych, lint i instrumentacji w tym workflow. |
| BF-201 | P2 | WebUI workflow sprawdza składnię i klienta API, bez testów DOM i cyklu logowania/wylogowania w przeglądarce. |
| BF-202 | P1 | ARM64 workflow nie ma pull_request; regresja specyficzna dla ARM może zostać wykryta dopiero po scaleniu. |
| BF-203 | P2 | Desktop pull_request paths nie obejmuje config/** ani data/**, mimo kopiowania tych katalogów w CMake; zmiany wyłącznie w nich mogą ominąć ten workflow. |
| BF-204 | P2 | Pico pull_request paths pomija include/sensor/SerialProtocolConfig.hpp, obecny w push paths. |
| BF-205 | P2 | Arduino core i biblioteka HX711 instalowane bez przypięcia wersji. Ograniczona odtwarzalność kompilacji. |
| BF-206 | P2 | Wszystkie sześć workflow używa tagów wersji akcji zamiast pełnych SHA; przypiąć zaufane wersje i automatyzować aktualizacje. |
| BF-207 | P2 | ARM64 container debian:trixie bez digest; odtwarzalność ograniczona. |
| BF-208 | P2 | Desktop workflow testuje Debug, ARM64 Release; brak symetrycznej macierzy konfiguracji w tych workflow. |
| BF-209 | P2 | CMake komentarz core bez Qt sprzeczny z wymaganym Qt5 Core i linkowaniem Qt5::Core. |
| BF-210 | P2 | CMake używa pthread bezpośrednio mimo find_package(Threads); ograniczenie przenośności. |
| BF-211 | P1 | CMake pozwala pominąć GUI przy braku Qt Charts/Widgets; proces wydania musi wymagać rzeczywistego targetu. Desktop i ARM64 workflow już sprawdzają plik wykonywalny, więc ryzyko dotyczy innych ścieżek budowania. |
Pozytywne: minimalne permissions contents:read, limity czasu większości zadań, weryfikacja artefaktów, test instalacji i deinstalacji Desktop, kontrola architektury ARM64 i suma SHA256. Nie sprawdzono aktualnych wyników Actions ani nie uruchomiono kompilacji. 211 pozycji, nie 211 niezależnych potwierdzonych błędów.
## Wstępna konsolidacja przyczyn źródłowych
1. Wspólny kontrakt pomiaru: jednostki, kalibracja, czas, jakość, zakres i utrata sygnału.
2. Wspólny automat bezpieczeństwa treningu i gier: pauza, neutralne uzbrojenie, limity obciążenia.
3. Integralność sesji: niezmienny kontekst pacjenta, trwały dziennik, idempotencja i transakcje.
4. Bezpieczeństwo sesji API: generacje tokenów, limity pamięci, TLS, autoryzacja.
5. Metrologia i semantyka kliniczna: wymiary fizyczne, dostępność parametrów, walidacja.
6. Bramy jakości: testy negatywne, macierz platform, sprzęt i dokumentacja.
Kolejność napraw: najpierw bezpieczeństwo pomiaru i pacjenta, następnie trwałość danych i kontrola dostępu, później parytet interfejsów oraz ergonomia. Szczegółowa deduplikacja i kryteria odbioru pozostają otwarte.

## Etap XXV — rejestr konsolidacyjny i kryteria odbioru
Automatyczne zliczenie tabel: 211 pozycji, 125 P1, 86 P2, zero P0/P3 w dotychczasowym rejestrze. Brak P0 nie jest dowodem bezpieczeństwa. Grupy robocze poniżej są przypisaniem podstawowym, nie dowodem identyczności ustaleń.
| Pakiet | Zakres | BF |
|---|---|---|
| A | Akwizycja i kalibracja | 001-003,009,013-038,064-071 |
| B | Metrologia i wzory | 043-063,150-151 |
| C | Trening i gry | 072-149,152-157 |
| D | Trwałość danych | 039-042,159-161,179-186 |
| E | Bezpieczeństwo i API | 005-006,162-178,188-198 |
| F | Parytet i jakość | 004,007-008,010-012,158,187,199-211 |
BF-024 i BF-055 dotyczą katalogu gier; przenieść wykonawczo do F. BF-190 współdzieli przyczynę BF-175; BF-187 doprecyzowuje BF-158; BF-098/106/128/148/149 wspólny zegar świeżości; BF-111/116/121/129/133/134/138/140 wspólna polityka utraty sygnału, ale osobne regresje. Zachować identyfikatory i dowody.
### Kryteria odbioru
- A: testy utraty ramek, duplikatów, rollover, restartu, nasycenia, nieaktualnej kalibracji, rozłączenia; brak prezentacji nieważnego pomiaru jako ważnego.
- B: testy analityczne na syntetycznych przebiegach, jednostki SI, niedostępność parametrów przy brakujących danych; niezależna walidacja metrologiczna.
- C: wszystkie 18 trybów testowane pod kątem utraty sygnału, pauzy, wznowienia, neutralnego uzbrojenia i limitów indywidualnych; alarmy kliniczne mają pierwszeństwo.
- D: testy awarii zapisu, ponowienia, równoległych procesów, zmiany pacjenta i restartu; brak cichej utraty danych i podwójnego zapisu.
- E: testy 401, spóźnionych odpowiedzi, logout, ograniczeń rozmiaru, autoryzacji i TLS; brak danych pacjenta w nieautoryzowanym kontekście.
- F: Debug/Release, ARM64/x86-64, Android lint/testy, WebUI przeglądarka, firmware; artefakty powiązane z SHA, testy sprzętowe i kliniczne osobno.
### Weryfikacja CI
Zapytanie o workflow dla 4e4a4198bebf282f372edca10d891c9afcc5bb1d zwróciło pustą listę; użyty endpoint obejmuje tylko przebiegi PR, więc nie dowodzi braku ani niepowodzenia CI main. Nie potwierdzono aktualnej kompilacji.
### Bramy wydania
G1: poprawność i bezpieczeństwo pomiaru; G2: bezpieczeństwo treningu; G3: integralność danych i kontrola dostępu; G4: regresje platformowe; G5: odbiór sprzętowy i ocena kliniczna zgodna z przeznaczeniem. Nie uznawać aplikacji za gotową klinicznie na podstawie samego audytu statycznego.

## Etap XXVII — dziennik akwizycji i hasła
Źródła: src/data/AcquisitionJournal.cpp 92f1a9faf58d908952bde426532fb178f5dfac69 oraz src/core/PasswordHasher.cpp 2ba998888d080a7aeaf449a12d68c15df180cf4a (całość).
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-212 | P1 | append potwierdza próbki przed flush; do 255 próbek może pozostać w RAM przy typowych małych rekordach. Sprawdzić harmonogram flush i kontrakt trwałości w wywołujących modułach. |
| BF-213 | P1 | append dodaje rekord przed sprawdzeniem łącznego rozmiaru; dwa poprawne indywidualnie rekordy mogą przekroczyć MaxBatchPlainBytes+4096, powodując powtarzalne odrzucanie następnego rekordu. Flush poprzedniego pakietu przed dodaniem. |
| BF-214 | P1 | recover i readAfter filtrują QDir::Readable, więc nieczytelne pliki mogą zostać pominięte; wykrywać wszystkie pliki i jawnie odrzucać brak dostępu. |
| BF-215 | P1 | readAfter nie sprawdza ciągłości między pakietami, w przeciwieństwie do recover; usunięcie pakietu po inicjalizacji może dać niekompletną historię bez błędu. |
| BF-216 | P1 | recover nie posiada zewnętrznego uwierzytelnionego punktu końcowego; usunięcie końcowych pakietów nie zostanie wykryte przez samą ciągłość. Rozważyć manifest i model zagrożeń. |
| BF-217 | P1 | readAfter dekoduje wszystkie pakiety i zwraca nieograniczony QVector pod mutexem; stronicować, ograniczyć pamięć i czas blokady. |
| BF-218 | P1 | QMutex chroni tylko instancję; dwa procesy mogą zapisać ten sam zakres do tej samej ścieżki QSaveFile. Wymaga blokady międzyprocesowej lub pojedynczego właściciela. |
| BF-219 | P2 | decodeBatch nie sprawdza format_version mimo zapisu pola; jawna walidacja wersji i migracji. |
| BF-220 | P2 | Qt5 JSON reprezentuje liczby jako double; sekwencje powyżej 2^53 nie są ogólnie dokładne mimo dopuszczenia qint64. Użyć ciągu dziesiętnego lub ograniczyć zakres. |
| BF-221 | P2 | PasswordHasher dopuszcza 100000–2000000 iteracji; zweryfikować domyślną politykę, benchmark na Raspberry Pi i migrację starszych skrótów. Nie jest to dowód złamania hasła. |
| BF-222 | P2 | PasswordHasher nie ogranicza długości hasła poza INT_MAX ani długości encoded przed substr; limity wejściowe w warstwie usług wymagają weryfikacji. |
Pozytywne: AES-GCM, atomowy QSaveFile bez direct fallback, uprawnienia właściciela, kontrola kolejności w recover, losowa sól 16 B, PBKDF2-SHA256, CRYPTO_memcmp. Nie wykonano testów awarii dysku, restartu ani benchmarków. Rejestr 222 pozycji.

## Etap XXVIII — firmware Pico
Źródła: firmware/pico/main.cpp 62f430195532269f9d39d2d0955c1314c6eeed87 (całość), firmware/pico/CMakeLists.txt, tests/pico_firmware_safety_regression.py, docs/PICO_FIRMWARE_MEASUREMENT_STATUS.md, .github/workflows/pico-firmware.yml.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-223 | P1 | STATUS zwraca READY=1 bez akwizycji czujnika; rozdzielić gotowość diagnostyczną i pomiarową, zweryfikować interpretację hosta. |
| BF-224 | P2 | Brak akwizycji i ramek pomiarowych w Pico jest udokumentowanym brakiem funkcjonalnym, nie ukrytą awarią. |
| BF-225 | P2 | watchdog_update wyłącznie przed wewnętrzną pętlą UART; ciągły napływ danych może opóźniać obsługę watchdog. Test obciążeniowy, ograniczyć budżet pracy pętli. |
| BF-226 | P2 | Niepoprawny znak ASCII ustawia discardingOversizedLine, a odpowiedź zgłasza COMMAND_TOO_LONG; rozróżnić przyczynę błędu. |
| BF-227 | P2 | Niepełna linia pozostaje w buforze bez timeout; kolejna transmisja może zostać połączona z poprzednią. Test przerwania i wznowienia. |
| BF-228 | P2 | Wersja protokołu w odpowiedziach zakodowana literalnie mimo wspólnego SerialProtocolConfig; ryzyko rozbieżności po aktualizacji. |
| BF-229 | P1 | Test bezpieczeństwa Python sprawdza obecność/nieobecność tekstów, nie zachowanie parsera; nie dowodzi fail-closed dla wszystkich wejść. Dodać wykonywalne testy parsera i fuzzing. |
| BF-230 | P2 | SAFE odpowiada OK bez zmiany stanu; obecnie brak wyjść terapeutycznych, więc nie jest to dowód niebezpiecznego sterowania. Udokumentować semantykę diagnostyczną. |
Pozytywne: ograniczony bufor, odrzucanie całej wadliwej linii, watchdog, brak sterowania terapeutycznego, SDK 2.1.1. Nie wykonano kompilacji ani testów fizycznych. 230 pozycji (134 P1, 96 P2).

## Etapy XXIX–XXXI — klucze, dane i konfiguracja (przegląd częściowy)
Źródła: src/core/Application.cpp 11b7ec4bd7284b302b616d744f38bd6ac128a58a, src/core/ConfigManager.cpp cbb3e603a166e6ed6b90f2084c3392fd69be06fb, src/data/DataManager.cpp d8ecdb462a371f9b3b42252612f29cd1c5260a2b, src/core/Logger.cpp 6da79d6be52db7a5f39faedd229046d1bb312844. Wybrane fragmenty.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-231 | P1 | Application przekazuje ten sam materiał klucza środowiskowego do Authentication, DataManager, JsonResourceRepository i API; rozdzielić domeny kluczy i zweryfikować rotację. Powiązane BF-162/163. |
| BF-232 | P1 | DataManager::setEncryptionEnabled przy braku klucza ustawia false i zwraca void; wywołujący może nie zauważyć niepowodzenia i zapisać plaintext. Zwracać błąd i blokować zapis przy wymaganej ochronie. Application ma własną kontrolę wstępną. |
| BF-233 | P1 | DataManager::savePatientData ignoruje argument encrypt, natomiast zapis ćwiczeń respektuje encrypt && encryptionEnabled; niespójny kontrakt ochrony. Sprawdzić wywołania i klasyfikację danych. |
| BF-234 | P1 | loadPatientData zwraca pusty PatientData przy braku pliku, błędzie deszyfrowania i niepoprawnym rekordzie; rozróżnić brak danych od awarii integralności. |
| BF-235 | P1 | loadExerciseResults pomija obiekty bez identyfikatorów, akceptuje rekord z dowolnym jednym z id/exerciseId/patientId; wymaga walidacji schematu i relacji. |
| BF-236 | P1 | Migracja legacy zachowuje pliki źródłowe; przy przejściu na szyfrowanie wymaga jawnego planu zabezpieczenia starych kopii. Nie usuwać automatycznie dokumentacji. |
| BF-237 | P2 | ConfigManager waliduje port MariaDB jako double w zakresie 1–65535 bez widocznej kontroli całkowitości w tym warunku. |
| BF-238 | P2 | Logger::operator= blokuje dwa mutexy w kolejności this, other; przeciwbieżne przypisania mogą się zakleszczyć. Użyć scoped_lock; sprawdzić użycie. |
| BF-239 | P1 | Logger kontynuuje działanie po błędzie otwarcia pliku; rozróżnić log diagnostyczny od wymaganego dziennika audytowego i sygnalizować degradację. |
| BF-240 | P2 | Logger::flush i zapis opierają wykrywanie błędów na wyjątkach; zweryfikować maskę exceptions i sprawdzać stan strumienia. |
Pozytywne: Application odrzuca brak klucza przy włączonym szyfrowaniu, nie przełącza po cichu MariaDB na pliki, DataManager czyści własny klucz OPENSSL_cleanse i stosuje uprawnienia właściciela. Nie potwierdzono rotacji kluczy, migracji ani testów wykonawczych. Rejestr 240 pozycji (141 P1, 99 P2). Etapy XXIX–XXXI pozostają częściowe.

## Etap XXXII — integralność relacji i usuwanie dokumentacji
Źródła: src/tab/PatientTab.cpp 7b0c36440a463091f6be59b33912540140141947, src/data/JsonResourceRepository.cpp 71f8095bcb21bf6b136388ae5af43cf6e42e250a, src/core/Application.cpp 11b7ec4bd7284b302b616d744f38bd6ac128a58a, wybrane funkcje.
| ID | Priorytet | Dowód i zalecenie |
|---|---|---|
| BF-241 | P1 | PatientTab::deleteSelectedPatient usuwa wiersz przed potwierdzeniem trwałego usunięcia; Application może odrzucić operację z powodu referencji lub konfliktu wersji bez przywrócenia wiersza w pokazanej ścieżce. |
| BF-242 | P1 | clearAllPatients emituje osobne żądania i bezwarunkowo zeruje tabelę; możliwa częściowa realizacja bez podsumowania błędów. |
| BF-243 | P1 | Application ignoruje wynik QFile::remove legacy patient.json; pozostały plik może zostać ponownie zmigrowany przy starcie. Test odmowy usunięcia i restartu. |
| BF-244 | P2 | validatePesel używa QChar::isDigit i sumy kontrolnej, nie wymaga ASCII ani poprawnej daty zakodowanej w PESEL. |
| BF-245 | P1 | Repozytorium dopuszcza dowolny niepusty identyfikator pesel do 32 znaków, Desktop wymaga 11 cyfr z sumą; rozróżnić PESEL od alternatywnego identyfikatora i ujednolicić kontrakt. |
| BF-246 | P1 | Kontrola unikalności i referencji filtruje QDir::Readable, przez co niedostępne rekordy mogą zostać pominięte; fail closed. Powiązane BF-214. |
| BF-247 | P1 | validatePayload sprawdza trimmed patient_id, ale create/update zapisuje oryginalny payload; remove porównuje nieprzycięty patient_id. Białe znaki mogą ominąć kontrolę zależności. Normalizować przed zapisem. |
| BF-248 | P1 | training-results dopuszcza pusty patient_id przy powiązanej sesji z pacjentem; kontrola zgodności tylko gdy oba niepuste. Wymaga jawnej polityki sesji anonimowych i dziedziczenia identyfikatora. |
| BF-249 | P1 | writeRecord po commit przy błędzie setPermissions usuwa plik; podczas update może usunąć nową wersję po zastąpieniu starej. Ustawiać uprawnienia przed commit, test awarii. |
| BF-250 | P2 | Kontrola unikalności i usuwania skanuje wszystkie pliki zależnych kolekcji pod mutexem; indeksowanie i test skalowania. |
Pozytywne: optimistic versioning, blokowanie usuwania pacjenta z zależnościami w 11 kolekcjach, walidacja powiązań rehabilitacyjnych, zachowanie legacy przy nieudanym usunięciu kanonicznym. Nie wykonano testów. Rejestr 250 pozycji (149 P1, 101 P2).

## Rejestr napraw — 2026-12-02
| ID | PR | Stan | Dowody |
|---|---|---|---|
| BF-097 | #287 | Scalone | Test regresyjny 84a7be99; CI success 46782071510, 46782071472, 46782071556; merge d8e54a1921c7f6b03e69105fba276aa171743a11. |
| BF-056 | #288 | Zapisane, CI success, niescalone | ade96170; CI 46782120367, 46782120381, 46782120411; ponowna kontrola mergeability po zmianie main. |
Walidacja sprzętowa i kliniczna nie została wykonana.

### Rejestr napraw — 2026-12-02
- BF-097: PR #287 scalony, potwierdzono stan GitHub.
- BF-056: PR #288, head ade961702347eacd0e26f3093135c2db46aad0b9, trzy procesy CI success (Desktop, security, patient privacy), squash 35c4448689f67286e2f201ef739bf32d12d021c1.
- BF-013–015: PR #289, cdbf8697ac82f344206c1cfafa6e573cab6891a8, kontrola świeżości 100 ms, testy i walidacja sprzętowa oczekują; nie scalono. BF-014 stabilność kalibracji nadal wymaga weryfikacji.
- Automatyczna recenzja Codex ograniczona limitem użycia (komentarz PR #287).

- BF-013–015: PR #289 updated: 3f5856451d74b8d6d8d9dd1b7da6a64b00b7a024 (latched expiry), 593c4aeaf405ff10575e0a7eeea9038253cb2956 (executable simulated-clock regression). Desktop CI queued; firmware CI not yet confirmed. Calibration stability and hardware validation pending.
- BF-249: PR #290, 43ab254cb0532f374d4822c1c34be4c8d3a5f85f, permissions before QSaveFile commit; regression and platform validation pending. Not merged.

- BF-013–015: PR #289 merged 9557a4f757173f6c26ddd3fa9da4bc77444f8607; five CI workflows passed including Arduino Nano. Codex review failed due to usage limit; no inline review threads returned. Hardware and calibration stability remain unverified.
- BF-249: PR #290 regression 1d990dc64297d23039b98ec0f3f515fb08bfda16, Desktop/security/privacy CI success; merged 65fde0962c45b7fb0e61945570e24ba30042644b. Permission failure injection and Windows ACL validation remain outstanding.

- BF-031 (P1), PR #294, draft, not merged: regression 3ba327bd79d9d132446be9db88294e8ed04643cc; implementation efb389c953c1e5801bbf386948cb3f8806175a9f. Exact-SHA file re-reads confirmed both. Nonfinite or inverted configured measurement bounds now throw std::invalid_argument rather than silently widening the accepted range. Default and equal finite bounds unchanged. Regression covers NaN, infinity and reversed bounds. CI and startup error propagation remain to be verified; this does not establish a clinically safe default range. State: VERIFY; next: confirm exact-head CI and caller error handling.

- BF-032 (P1), PR #291, draft, not merged: prior head aef6dd1f35f5679e1dc6ea71e93bf51f7b79c627 passed Desktop/security/privacy CI. Cross-callback mutual removal regression added in 95b589831f3a4c7eb5696b3094fe39c3ab19883e; cyclic-wait prevention in 268c7f13bb7663616fe5b7f968c59f1693b6a06c; explicit callback-context/non-callback drain contract in 4d7ec2bab973b6dc0c610378cc44b66d2a60c8b8. All three source writes verified by re-reading exact commits. New regression red/green execution not yet confirmed; CI for the new head not yet available at recording. Callback-context removal is nonblocking for busy subscriptions; callers must preserve captured state until an external drain barrier completes. Review subscriber lifecycle assumptions before merge. BF-033 delivery ordering and BF-030 timestamp validation remain separate open work. No hardware or clinical validation. State: VERIFY; next: confirm CI on current PR head and inspect lifecycle call sites.

- BF-031: #294 merged e00282724546d2a2a91db2c4afff84e27171a846; prior head ceb528004d22d739f4b3f99cc190b1e3d222c69b passed 3/3 CI. BF-032: prior head d7a34ce239f4988852a512bd6dd4101d8f70bbc2 passed 3/3 CI (46973292840, 46973292931, 46973292882), Desktop CTest 35/35. Reconciled with main preserving BF-031 bounds guard and regression. Repeat CI on new head; callback lifecycle review and independent BF-033 remain open.

### Bieżący rejestr napraw i wznowienie

[Indywidualne wpisy napraw, zweryfikowane scalenia i kolejka wznowienia](audit/repairs/README.md). Historyczne wpisy powyżej zachowano jako ślad audytowy; bieżący status należy odczytywać z rejestru oraz aktualnych PR.
