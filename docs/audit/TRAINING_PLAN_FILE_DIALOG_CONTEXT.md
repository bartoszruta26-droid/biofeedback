# Plan treningowy: stan aplikacji podczas wyboru pliku

Scenariusz odbioru dwóch poleceń w karcie **Trening**: **Wczytaj plan treningowy** i **Eksport planu treningowego**. Używaj wyłącznie tymczasowego katalogu i syntetycznego planu. Nie podłączaj czujnika, nie używaj prawdziwej kartoteki. To oczekiwania wynikające z [kodu](../../src/tab/TrainingTab.cpp), nie wynik ręcznej próby Qt.

| Sytuacja | Wczytywanie planu | Eksport planu |
|---|---|---|
| Zamknięcie okna wyboru bez ścieżki | Bieżący plan pozostaje bez zmian. Nie ma komunikatu o udanym imporcie. | Nie powstaje nowy plik. Nie ma komunikatu o udanym eksporcie. |
| W chwili powrotu z okna stan testowy wskazuje aktywny trening lub inny kontekst niż przy otwarciu | Nawet po zwróceniu poprawnej ścieżki importer nie jest wywołany. Porównaj plan właściwy dla aktualnego kontekstu z jego stanem sprzed próby. | Nawet po zwróceniu ścieżki eksporter nie jest wywołany. Sprawdź, że przeznaczony na próbę nowy plik nie powstał. |
| Trening nieaktywny, kontekst się nie zmienił, zwrócono poprawną ścieżkę | Poprawny syntetyczny plik może zastąpić testowy plan; sprawdź jego treść i komunikat. | Sprawdź komunikat oraz rzeczywistą obecność i zawartość testowego pliku. |

Drugi wiersz wymaga szczeliny testowej symulującej powrót z dialogu po zmianie stanu. Nie próbuj dokonywać tej zmiany kliknięciami przez modalne okno. Jeżeli test jej nie symuluje, zanotuj ten wiersz jako niewykonany. Ochrona porównuje stan na powrocie z dialogu; scenariusz nie dowodzi wykrycia przejściowej zmiany, która zdążyła się cofnąć.
