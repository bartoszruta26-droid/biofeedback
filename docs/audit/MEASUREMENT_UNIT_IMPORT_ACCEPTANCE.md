# Pomiary: wybór jednostki po wczytaniu sesji

Cel: sprawdzić ustawienie **Jednostka** na karcie **Pomiary**, niezależnie od
globalnego motywu i rozmiaru nawigacji. Próba nie obejmuje kalibracji ani
interpretacji wyniku. Użyj odizolowanej konfiguracji Desktop bez podłączonych
urządzeń i nowej fikcyjnej kartoteki o identyfikatorze `test`. Nie używaj
kartotek ani pomiarów rzeczywistych.

Zapisz poniższy syntetyczny przykład jako tymczasowy plik `synthetic-raw.json`.
To struktura surowej próbki używana przez regresję JSON, nie zapis prawdziwej sesji.

```json
{"sessionId":"raw","patientId":"test","samples":[{"value":-4,"elapsedTimeSeconds":0,"unit":"count"}],"series":[]}
```

| Krok | Oczekiwany wynik |
| --- | --- |
| Otwórz pustą kartę **Pomiary** i znajdź **Ustawienia karty → Jednostka**. | Lista jest dostępna i pokazuje **RAW (ADC)** w świeżej konfiguracji. Nie wybieraj N ani kgf: wymagają poprawnego profilu kalibracji. |
| Wybierz fikcyjną kartotekę i użyj **Wczytaj… → Wczytaj sesję JSON…** na kopii przykładu. | Po udanym imporcie lista pokazuje **RAW (ADC)**, ale jest nieaktywna mimo braku trwającego pomiaru. Podpowiedź wyjaśnia blokadę do resetu sesji. |
| Na tej wyłącznie syntetycznej sesji użyj **RESET SESJI**, ale nie potwierdzaj. | Odczyt pozostaje w sesji, a lista pozostaje zablokowana. |
| Potwierdź reset wyłącznie tej próbki i ponownie sprawdź listę. | Na pustej karcie lista jest dostępna. Wejściowy plik nie zmienia zawartości: można porównać jego sumę SHA-256 sprzed próby i po niej. |

Podstawa: [MeasurementTab](../../src/tab/MeasurementTab.cpp), funkcje
`canChangeUnit`, `updateUnitSelection`, `importFromJSON` i
`requestResetSession`; [regresja formatu JSON](../../tests/measurement_json_regression.cpp).
Zweryfikowano zgodność scenariusza z kodem. Próba w uruchomionym Desktop Qt
pozostaje do wykonania.
