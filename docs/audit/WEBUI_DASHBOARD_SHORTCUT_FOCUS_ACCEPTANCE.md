# WebUI: fokus skrótu modułu po zmianie szerokości

W lokalnej instancji testowej, bez sprzętu i zapisanych danych, otwórz
**Pulpit**. Zacznij w oknie o szerokości do 700 pikseli CSS. Nie używaj
wstecznego przejścia z historii ani ponownego wczytania strony.

1. Przejdź Tabem do **Moduły systemu → Pomiary**. Nie aktywuj odsyłacza.
   Zanotuj fragment adresu i widoczny fokus.
2. Poszerz okno ponad 700 pikseli CSS bez klikania innej kontrolki strony.
   Panel skrótów znika. Oczekiwany fokus to odsyłacz **Pomiary** na stałym
   pasku bocznym, ale bieżący moduł pozostaje **Pulpit**. Sprawdź osobno
   fokus, znacznik aktywnej pozycji i adres. Samo przeniesienie fokusu nie
   powinno otworzyć Pomiarów.
3. Bez aktywowania odsyłacza ponownie zwęź okno. Zamknięty pasek boczny
   znika, a fokus powinien trafić na widoczny przycisk menu. Sprawdź, czy
   naciśnięcie Enter otwiera menu, a nie aktywuje ukrytego odsyłacza.

Jeśli narzędzie zmiany szerokości samo odbiera fokus stronie, zanotuj to
oddzielnie. Zapisz szerokość i fokus przed każdą zmianą i po niej.

Podstawa: [obsługa zmiany szerokości](../../platforms/webui/app.js)
i [test nawigacji ze zmianą szerokości](../../platforms/webui/app-navigation.test.js).
Scenariusz potwierdzono w źródle; próby przeglądarkowej nie wykonano.
