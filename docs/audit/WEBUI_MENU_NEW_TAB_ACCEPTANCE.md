# WebUI: otwarcie odsyłacza menu w drugiej karcie

Użyj lokalnej kopii WebUI z fikcyjnym API. Nie używaj prawdziwej kartoteki
ani urządzeń. W wąskim oknie otwórz menu na **Pulpicie**. Zanotuj adres
pierwszej karty i pozycję zaznaczoną jako bieżąca.

1. Kliknij odsyłacz **Pomiary** z modyfikatorem, którego używa Twoja
   przeglądarka do otwierania drugiej karty (na typowych konfiguracjach
   Ctrl albo Command). Jeżeli przeglądarka od razu pokaże drugą kartę,
   wróć do pierwszej przed oceną jej stanu.
2. Druga karta ma mieć adres z fragmentem `#measurements`. W pierwszej
   karcie ścieżka i bieżący Pulpit pozostają bez zmiany. Samo otwarcie
   odsyłacza w drugiej karcie nie powinno uruchomić obsługi przejścia
   WebUI w pierwszej. Zapisz osobno rzeczywisty stan panelu menu:
   przeglądarka lub menedżer okien mogą osobno zmienić fokus.
3. Dla porównania kliknij ten sam odsyłacz zwyczajnie. Widok w pierwszej
   karcie ma się zmienić na **Pomiary**, a menu kompaktowe ma się zamknąć.
   Zapisz, czy nawigacja przeniosła fokus na wskaźnik bieżącej nawigacji.

[Test modelu DOM](../../platforms/webui/app-navigation.test.js) sprawdza,
że kliknięcia z modyfikatorem nie są przechwytywane przez WebUI.
Nie potwierdza samodzielnie otworzenia drugiej karty w przeglądarce;
ten opis jest instrukcją próby, nie jej wynikiem.
