# WebUI: fokus przycisku menu po poszerzeniu okna

Użyj lokalnej instancji testowej bez sprzętu i zapisanych danych. Zacznij
na Pulpicie z oknem do 700 pikseli CSS. Zapisz adres i bieżący moduł.

1. Przejdź Tabem na przycisk **Menu nawigacji**. Pozostaw menu zamknięte.
   Poszerz okno ponad 700 pikseli CSS bez wybierania innej kontrolki
   w interfejsie. Fokus powinien przejść na tekst bieżącej ścieżki
   nawigacji; ukryty przycisk nie może zachować fokusu.
2. Powtórz próbę z menu otwartym i fokusem nadal na jego przycisku.
   Po poszerzeniu tymczasowe menu traci stan rozwinięcia, a stały pasek
   boczny jest widoczny. Fokus przechodzi na bieżącą ścieżkę i nie
   zmienia modułu ani adresu.
3. Po każdej próbie naciśnij Tab, aby sprawdzić, czy fokus nie ugrzązł
   na ukrytej kontrolce. Zapisz osobno wynik dla obu stanów menu.
   Jeśli narzędzie do zmiany szerokości odbiera fokus stronie,
   zanotuj to oddzielnie i nie licz jako wyniku próby.

### Sprawdzenie dokładnej granicy

Dodatkowo ustaw szerokość obszaru strony na **701**, potem **700** i znów
**701 pikseli CSS**, pozostając na **Pulpicie**. Przy 701 pikselach widoczny
ma być stały pasek nawigacji, a przycisk menu ma być ukryty. Przy 700
pikselach przycisk ma się pojawić, a pasek ma pozostać ukryty do otwarcia
menu. Przed powrotem do 701 ustaw fokus na przycisku i sprawdź, czy przejdzie
na bieżącą ścieżkę, bez zmiany adresu. Oceniaj widoczność i fokus oddzielnie.

Zapisz szerokość obszaru strony, nie szerokość zewnętrzną okna. Jeśli
narzędzie do zmiany szerokości odbiera fokus, wynik widoczności pozostaje
użyteczny, ale próbę przeniesienia fokusu oznacz jako niewykonaną.

Podstawa: [obsługa zmiany szerokości](../../platforms/webui/app.js)
i [regresja fokusu ukrywanego przycisku](../../platforms/webui/app-navigation.test.js).
Scenariusz sprawdzono w kodzie; nie wykonano próby w przeglądarce ani z czytnikiem.
