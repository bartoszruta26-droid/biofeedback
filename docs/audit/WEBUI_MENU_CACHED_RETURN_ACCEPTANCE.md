# WebUI: powrót do otwartego menu z pamięci przeglądarki

Próba dotyczy powrotu do **tej samej strony**, a nie przejścia między
modułami przez zmianę fragmentu adresu. Użyj tylko lokalnej instancji
testowej bez danych rzeczywistych i bez podłączonego sprzętu.

1. Przy szerokości do 700 pikseli CSS otwórz WebUI w module **Diagnostyka**.
   Klawiaturą otwórz menu i upewnij się, że fokus jest na pozycji menu.
   Zanotuj fragment adresu, aktywną pozycję oraz stan rozwinięcia.
2. Przejdź w tej samej karcie na inną lokalną stronę, a następnie użyj
   przycisku **Wstecz** przeglądarki. Oceniaj zachowanie tej ścieżki tylko,
   jeżeli na powracającej stronie zdarzenie `pageshow` ma
   `persisted === true`. Gdy przeglądarka wczytała stronę od nowa, oznacz
   próbę jako niewykonaną, nie jako zaliczoną lub nieudaną.
3. Powtórz oba warianty:

| Szerokość po powrocie | Oczekiwane zachowanie |
| --- | --- |
| Nadal do 700 pikseli CSS | Menu pozostaje rozwinięte, stan przycisku jest zgodny z widocznością, a aktywna pozycja nadal odpowiada fragmentowi adresu. Sprawdź, czy następny Tab nie trafia na ukrytą kontrolkę. |
| Powyżej 700 pikseli CSS, po zmianie szerokości na innej stronie | Znacznik rozwinięcia wąskiego menu zostaje wyzerowany; stały pasek nawigacji pozostaje widoczny. Jeżeli fokus jest na widocznej pozycji paska, kod nie powinien jej zmieniać. Jeżeli fokus pozostał na ukrytym przycisku menu, powinien przejść do etykiety bieżącego widoku. |

Zapisz szerokość, wartość `persisted`, fragment adresu, stan rozwinięcia
i pierwszy widoczny element po naciśnięciu Tab. Nie zakładaj, że przeglądarka
zawsze przywróci ten sam element fokusu niezależnie od działania aplikacji.

Podstawa: [obsługa `pageshow` i zmiany szerokości](../../platforms/webui/app.js)
oraz [syntetyczne testy nawigacji](../../platforms/webui/app-navigation.test.js).
Procedura zweryfikowana w źródle; nie uruchamiano jej w przeglądarce.
