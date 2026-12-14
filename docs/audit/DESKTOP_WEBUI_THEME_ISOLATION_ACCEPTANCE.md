# Odbiór: niezależne ustawienia motywu Desktop i WebUI

Próba porównuje dwa osobne ustawienia wyglądu, nie synchronizację danych.
Użyj pustego profilu aplikacji Qt i oddzielnego profilu przeglądarki
z lokalną instancją testową. Nie używaj rzeczywistej kartoteki ani sprzętu.
Jeżeli nie masz już gotowego środowiska próbnego dla obu klientów, oznacz
scenariusz jako niewykonany. Nie zmieniaj konfiguracji dostępu.

1. W Desktop wybierz **Jasny**, zatwierdź i otwórz **Diagnostykę**.
   W WebUI również ustaw **Jasny**, aby zacząć z jednolitym widokiem.
2. W przeglądarce przełącz na **Ciemny** i odśwież stronę w tym samym profilu.
   WebUI powinno pozostać ciemne, a Desktop jasny, na tej samej karcie.
   Przed kolejnym krokiem wróć w samym WebUI do **Jasnego**.
3. W Desktop zastosuj **Ciemny**, zamknij aplikację i uruchom ją ponownie
   w tym samym profilu. Desktop powinien odtworzyć ciemny motyw. W tym
   samym czasie WebUI powinno pozostać jasne; potwierdź to również po
   odświeżeniu strony. Na koniec przywróć ustawienia obu profili próbnych.

Zapisz wersje klientów i wynik po każdym odświeżeniu. Zmiana koloru systemu
nie należy do próby: nie wybieraj trybu **Systemowy**. Jeśli przeglądarka
nie zapamiętuje preferencji, zanotuj oddzielnie problem lokalnego zapisu
i wynik kontroli w Desktop.

[Kod Desktop](../../src/gui/MainWindow.cpp) zapisuje motyw w ustawieniach
aplikacji. [Kod WebUI](../../platforms/webui/app.js) zapisuje go w lokalnym
magazynie przeglądarki. Są to osobne ścieżki w źródle. Próby z oboma
uruchomionymi klientami nie wykonano.
