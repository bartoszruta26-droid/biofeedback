# WebUI: Wstecz między modułami przy otwartym menu

Użyj lokalnej instancji z atrapą API, bez urządzeń i bez danych
rzeczywistych. Ustaw obszar strony na nie więcej niż 700 pikseli CSS.
Nie przechodź na inną stronę ani do innej karty przeglądarki.

1. Z **Pulpitu** otwórz menu klawiaturą i wybierz **Diagnostykę**.
   Zapisz fragment adresu i pozycję oznaczoną jako bieżąca.
2. Otwórz menu ponownie przyciskiem **Menu nawigacji**. Sprawdź, czy
   jest rozwinięte i czy fokus pozostaje na pozycji wewnątrz menu.
3. Użyj klawiaturowej komendy **Wstecz** swojej przeglądarki.
   Oczekuj powrotu do **Pulpitu**, zamknięcia menu, aktualizacji
   bieżącej pozycji i przeniesienia fokusu z ukrytego menu na ścieżkę
   bieżącego widoku. Sprawdź, czy kolejny Tab trafia na widoczną kontrolkę.
4. Powtórz z zamkniętym menu i fokusem na przełączniku motywu.
   Powrót ma zmienić moduł, nie odbierać fokusu tej widocznej kontrolce,
   jeżeli przeglądarka pozostawiła fokus w treści strony.

Zapisz oddzielnie adres, widok, widoczność menu i fokus. Jeżeli
komenda przeglądarki przeniosła fokus poza stronę, nie zaliczaj
na tej podstawie próby fokusu. To test zmiany fragmentu adresu
w tej samej stronie, nie [powrotu z pamięci przeglądarki](WEBUI_MENU_CACHED_RETURN_ACCEPTANCE.md).

Podstawa: [obsługa zmiany adresu](../../platforms/webui/app.js) i
[syntetyczna regresja nawigacji](../../platforms/webui/app-navigation.test.js).
Nie wykonano próby w przeglądarce ani z czytnikiem.
