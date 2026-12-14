# WebUI: menu mobilne przy ograniczeniu ruchu

Otwórz lokalną instancję WebUI z testowym API i pustą bazą. Zaloguj się
zwykłym kontem przeznaczonym do testów. Sam statyczny podgląd bez API lub
ekran logowania nie wystarczą: menu jest ukryte do zakończenia logowania.
Nie używaj produkcji, prawdziwych danych ani podłączonych urządzeń.

Ustaw obszar strony na szerokość 600 pikseli CSS, aby menu boczne było
dostępne jako wysuwany panel. Sprawdź, czy na Pulpicie widzisz przycisk
**Menu nawigacji**. Jeśli nie masz lokalnego konta testowego lub nie
możesz dotrzeć do Pulpitu, zapisz „próba niewykonana”, zamiast zmieniać
zabezpieczenia albo uznawać ukryte menu za problem z animacją.

1. Przy standardowym ustawieniu ruchu otwórz menu przyciskiem na pasku.
   Zamknij je przez Escape. Zapisz, czy panel się przesuwa i gdzie po
   zamknięciu wraca fokus klawiatury.
2. Włącz ograniczenie ruchu w systemie lub emulację
   `prefers-reduced-motion: reduce` w narzędziach deweloperskich.
   Przy tej samej szerokości powtórz otwarcie i zamknięcie.
   Panel ma się pojawić i zniknąć bez animacji przesuwania.
3. Niezależnie od animacji sprawdź, czy menu jest dostępne po otwarciu
   i czy przycisk odzyskuje fokus po Escape. Zapisz wersję przeglądarki
   oraz to, czy preferencja była rzeczywista, czy emulowana.

Reguła CSS wyłącza przejście panelu tylko przy wąskim widoku i aktywnej
preferencji. Analiza źródła nie zastępuje próby w przeglądarce.
