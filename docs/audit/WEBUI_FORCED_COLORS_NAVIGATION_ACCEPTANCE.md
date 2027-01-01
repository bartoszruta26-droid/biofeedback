# WebUI: odróżnienie bieżącej karty od fokusu w trybie wymuszonych kolorów

Użyj lokalnej instancji z fikcyjną odpowiedzią API. Nie otwieraj
rzeczywistych kartotek ani nie podłączaj czujnika. Włącz tryb wymuszonych
kolorów w środowisku testowym i zanotuj system, przeglądarkę oraz sposób
włączenia. Zmiana jasnego lub ciemnego motywu WebUI nie zastępuje tej próby.

| Krok | Co sprawdzić |
| --- | --- |
| Na szerokim ekranie otwórz **Diagnostykę**. | Bieżąca pozycja menu ma pionowy znacznik przy lewej krawędzi w polskiej wersji oraz stan `aria-current="page"`. |
| Przejdź Tabem na **Ustawienia**, ale nie używaj Enter. | Obrys fokusu jest na **Ustawieniach**, lecz znacznik bieżącej pozycji zostaje na **Diagnostyce**. Adres i widok pozostają bez zmian. |
| Naciśnij Enter na **Ustawieniach**. | Zmienia się widok, a stan bieżącej pozycji i znacznik przechodzą na **Ustawienia**. Zapisz osobno rzeczywiste położenie fokusu po przejściu. |
| Powtórz w wąskim widoku po otwarciu menu. | Gdy menu jest rozwinięte, nadal da się odróżnić fokus od bieżącej pozycji. Po wyborze sprawdź stan bieżącej pozycji po ponownym otwarciu menu. |

Potwierdzono [reguły CSS](../../platforms/webui/styles.css),
[stan bieżącej pozycji w kodzie](../../platforms/webui/app.js) i istnienie
[testu statycznego](../../platforms/webui/app-navigation.test.js).
Nie wykonano próby rzeczywistego renderowania, klawiatury ani czytnika.
