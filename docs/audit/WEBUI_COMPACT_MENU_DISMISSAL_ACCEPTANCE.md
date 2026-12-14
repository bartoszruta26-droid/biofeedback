# WebUI: fokus przy zamykaniu wąskiego menu

Użyj wąskiego okna (maksymalnie 700 pikseli CSS), pustej instancji testowej
i kontrolki niedotyczącej danych, np. przełącznika motywu.

| Próba | Oczekiwane zachowanie |
| --- | --- |
| Klawiaturą opuść otwarte menu, przechodząc na kontrolkę poza menu i przyciskiem menu. | Menu się zamyka, a fokus zostaje na nowej kontrolce. |
| W osobnym przebiegu kliknij kontrolkę poza otwartym menu tak, aby przeglądarka przeniosła na nią fokus. | Menu się zamyka i nie odbiera fokusu klikniętej kontrolce. |
| W osobnym przebiegu ustaw fokus na pozycji menu i kliknij puste tło. | Jeśli kliknięcie zostawiło fokus wewnątrz menu, kod przenosi go na widoczny przycisk menu. Jeżeli przeglądarka wcześniej usunęła fokus z pozycji, zanotuj rzeczywiste zachowanie. |

Po każdej próbie sprawdź stan rozwinięcia przycisku menu, położenie fokusu
oraz pierwszą pozycję po następnym **Tab**. Nie uznawaj samego zniknięcia
menu za zaliczenie testu klawiatury.

## Otwieranie klawiaturą na aktywnej pozycji

W przygotowanym środowisku testowym przejdź do **Diagnostyki** bez
zmiany ustawień i danych. Przy zamkniętym menu zanotuj adres, a potem
ustaw fokus na **Menu nawigacji** i naciśnij Enter. Widoczny fokus ma
trafić na **Diagnostykę**, nie na pierwszy odsyłacz. Sprawdź równocześnie,
że aktywna pozycja jest oznaczona, a adres i widok pozostają bez zmian.
Naciśnij Esc i zanotuj, czy fokus wrócił na przycisk menu. Powtórz z
**Ustawieniami**, żeby odróżnić działanie bieżącej pozycji od przypadku
jednego modułu. To próba w przeglądarce, nie wynik automatycznego testu.

Podstawa: obsługa `focusin` i `click` w [kodzie WebUI](../../platforms/webui/app.js).
Próby nie wykonano w przeglądarce i nie korzysta ona z kartotek.
