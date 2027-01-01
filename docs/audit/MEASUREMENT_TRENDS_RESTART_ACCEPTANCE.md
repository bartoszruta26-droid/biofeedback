# Pomiary: widoczność trendów po zmianie karty i po restarcie

Sprawdź wyłącznie ustawienie widoku, w pustym profilu Desktop, bez
kartoteki, urządzeń i plików. Nie uruchamiaj pomiaru.

1. Na karcie **Pomiary → Ustawienia karty** zaznacz **Pokaż trendy**.
   Przejdź do **Pulpitu** i z powrotem. Pole ma nadal być zaznaczone,
   a panel widoczny, ponieważ wracasz do tej samej karty aplikacji.
2. Pozostaw pole zaznaczone. Zamknij aplikację normalnie i uruchom ją
   w tym samym profilu. Ponownie otwórz **Pomiary**: pole ma być
   odznaczone, a panel ukryty. Ponowne włączenie ma pokazać panel,
   bez importu ani kasowania jakichkolwiek sesji.
3. Zapisz oddzielnie wynik powrotu do karty i wynik restartu. Ukrycie
   panelu po restarcie nie oznacza usunięcia historii.

[Źródło karty](../../src/tab/MeasurementTab.cpp) tworzy pole wyboru
bez odtwarzania stanu z preferencji i początkowo ukrywa panel.
[Okno główne](../../src/gui/MainWindow.cpp) tworzy kartę raz. To
scenariusz potwierdzony w kodzie, nie wynik ręcznej próby w Qt.
