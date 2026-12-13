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

Podstawa: [obsługa zmiany szerokości](../../platforms/webui/app.js)
i [regresja fokusu ukrywanego przycisku](../../platforms/webui/app-navigation.test.js).
Scenariusz sprawdzono w kodzie; nie wykonano próby w przeglądarce ani z czytnikiem.
