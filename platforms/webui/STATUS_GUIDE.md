# WebUI: jak czytać stan usługi i brak danych

Dotyczy WebUI, nie klienta Qt. Przykłady nie wymagają danych pacjentów ani podłączonego urządzenia.

| Komunikat | Co potwierdza | Co zrobić |
|---|---|---|
| **Sprawdzanie…** | Kontrola jeszcze trwa. | Poczekaj na wynik. Ponowne naciśnięcie nie uruchamia równoległej próby. |
| **Klient API niedostępny** | WebUI nie załadował klienta kontrolującego usługę. Nie sprawdził serwera. | Sprawdź, czy serwer statyczny udostępnia komplet plików WebUI, i wczytaj stronę ponownie. |
| **Gotowość niepotwierdzona** | Serwer odpowiedział, ale nie zwrócił stanu gotowości. | Sprawdź stan usługi i użyj **Sprawdź API ponownie**. |
| **Odpowiedź API nieczytelna** lub **Błąd HTTP** | Serwer odpowiedział, ale odpowiedź nie dała potwierdzenia gotowości. | Zanotuj komunikat i godzinę próby. Sprawdź konfigurację usługi zamiast traktować to jak pustą listę danych. |
| **Przekroczono czas oczekiwania na API** lub **API nieosiągalne** | Kontrola nie potwierdziła połączenia. Nie rozstrzyga to o stanie czujnika. | Sprawdź dostęp do usługi i ponów kontrolę. |
| **API dostępne** | Usługa zgłosiła gotowość. | Jeśli nie widać wyników, sprawdź komunikat w danym module, a nie tylko status API. |

**Ostatnia zakończona próba** pokazuje czas zakończenia kontroli, również nieudanej. To nie czas ostatniego udanego połączenia ani ostatniej próbki.

Jeżeli przy pierwszym otwarciu widnieje **Klient API niedostępny**, a czas zakończenia nie jest pokazany, WebUI nie wykonał jeszcze żądania do usługi. **Sprawdź API ponownie** jest w tym stanie nieaktywne. Sprawdź najpierw, czy pliki klienta WebUI zostały poprawnie załadowane, i odśwież stronę. To inny przypadek niż ponawianie kontroli po nieudanym żądaniu.

**Brak strumienia na żywo** na pulpicie WebUI nie oznacza zerowej siły czy rozłączenia czujnika. Ten widok nie odczytuje strumienia na żywo. Stan urządzenia sprawdza się w kliencie **Desktop**.

Po odświeżeniu archiwum rozróżnij trzy przypadki: **puste archiwum** (serwer poprawnie zwrócił pustą listę), **brak dopasowań** (pobrano wyniki, ale nie pasują do filtra) oraz **błąd odczytu** (nie wiadomo, co jest w archiwum). Wyczyść filtr tylko w drugim przypadku. Błąd odczytu nie jest dowodem braku rekordów.
