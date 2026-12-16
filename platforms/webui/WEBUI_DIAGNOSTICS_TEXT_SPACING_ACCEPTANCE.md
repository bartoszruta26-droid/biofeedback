# WebUI: odbiór większych odstępów tekstu w Diagnostyce

Użyj odizolowanej kopii panelu z atrapą odpowiedzi API. Nie loguj się
do prawdziwej instalacji, nie podłączaj urządzeń i nie używaj ich wpisów.
Jeśli nie masz makiety z dostępną kartą Diagnostyka, zapisz
„próba niewykonana”, nie podstawiaj produkcyjnej instalacji.

1. Otwórz **Diagnostykę** przy szerokości 360 px CSS. Zapisz punkt
   odniesienia bez zmienionych odstępów: przycisk **Sprawdź API ponownie**,
   jego obrys fokusu, opis odpowiedzi i czas ostatniej próby po jej zakończeniu.
2. W kopii testowej wymuś interlinię `1.5`, odstęp między znakami
   `0.12em`, między słowami `0.16em` i odstęp za akapitem `2em`.
   Nie zmieniaj rozmiaru pisma. Przykład do zastosowania w narzędziach
   deweloperskich na kopii:

   ```css
   #page-diagnostics, #page-diagnostics * {
     line-height: 1.5 !important;
     letter-spacing: .12em !important;
     word-spacing: .16em !important;
   }
   #page-diagnostics p { margin-block-end: 2em !important; }
   ```

3. Przejdź Tabem do przycisku, aktywuj go i pozwól fikcyjnej próbie
   zakończyć się. Porównaj stan przed, w trakcie i po sprawdzeniu.
   Zapisz, czy tekst przycisku, stanu, objaśnienia i czasu się mieści,
   czy obrys nie jest obcięty i czy do użycia przycisku nie trzeba
   przesuwać strony poziomo. Nie zaliczaj testu tylko dlatego, że
   po rozwinięciu okna komunikat ponownie jest czytelny.
4. Powtórz w szerszym widoku, gdy to potrzebne do odróżnienia problemu
   odstępów od wąskiego układu. Zapisz wersję przeglądarki i osobny wynik
   dla każdego stanu. Kontrola źródła nie zastępuje próby wizualnej.

Podstawa: [W3C: odstępy tekstu, 1.4.12](https://www.w3.org/WAI/WCAG21/Understanding/text-spacing.html),
[szablon](index.html) i [reguły wyglądu](styles.css).
Próba w przeglądarce: **niewykonana**.
