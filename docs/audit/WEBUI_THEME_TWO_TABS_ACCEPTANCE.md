# WebUI: motyw w dwóch kartach bez zmiany widoku

Otwórz dwa widoki tej samej lokalnej instancji testowej w jednym profilu
przeglądarki. Użyj wyłącznie danych fikcyjnych. Nie otwieraj kartotek ani
nie używaj urządzeń.

1. W karcie A otwórz **Pulpit**, a w B **Ustawienia**. Zapisz oba
   fragmenty adresu oraz tekst przy **Motywie interfejsu** w B.
2. Użyj przełącznika na górnym pasku A. Wróć do B bez przeładowania.
   Sprawdź, czy zmieniła się paleta i tekst **Jasny** lub **Ciemny**.
   Oba moduły i fragmenty adresów mają pozostać bez zmian.
3. Zmień motyw przełącznikiem w B. Sprawdź zmianę palety w A i to,
   czy przełącznik odzwierciedla nowy stan w obu kartach.
   Przejdź Tabem po widocznych kontrolkach; zanotuj ewentualne
   przeniesienie fokusu osobno od przełączenia karty przeglądarki.

Jeśli profil nie pozwala zapisywać preferencji, zanotuj to jako osobny
warunek, nie jako wynik synchronizacji. Sprawdzono potwierdzenie stanu
i obsługę zdarzeń w [źródle WebUI](../../platforms/webui/app.js).
Próba w działającej przeglądarce pozostaje do wykonania.
