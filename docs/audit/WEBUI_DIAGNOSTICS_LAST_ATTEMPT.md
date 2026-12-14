# Diagnostyka WebUI: godzina próby to nie godzina ostatniego sukcesu

Pole **Ostatnia zakończona próba** pojawia się po zakończeniu sprawdzenia API. Aktualizuje się po powodzeniu **i po błędzie**, więc świeża godzina nie dowodzi dostępności usługi. Wynik odczytaj osobno z wiersza statusu i komunikatu pod nim.

W lokalnej instancji z atrapą API przygotuj jedną odpowiedź prawidłową i jedną kończącą się błędem. Użyj różnych znaczników czasu z testowego zegara klienta.

1. Zakończ pierwszą próbę poprawną odpowiedzią i zanotuj status oraz czas.
2. Uruchom drugą próbę, ale odłóż jej rozstrzygnięcie. Poprzedni czas ma nadal dotyczyć zakończonego odczytu. Następnie zakończ próbę błędem: czas ma się uaktualnić, a status nadal wskazywać niepowodzenie.
3. Porównując raporty z dwóch komputerów, nie zakładaj, że widoczne godziny są w tej samej strefie. Tekst korzysta z lokalnej strefy zegara przeglądarki. Atrybut elementu `datetime` zawiera datę ISO z oznaczeniem UTC. To czas rejestrowany przez klienta, nie przez serwer.

[Kod odświeżania](../../platforms/webui/app.js) ustawia godzinę w sekcji wykonywanej po sukcesie lub wyjątku. [Istniejąca regresja](../../platforms/webui/app-navigation.test.js) pokrywa widoczność znacznika. Ta instrukcja opisuje interpretację wyniku; nie potwierdza sprawdzenia rzeczywistego API ani przeglądarki.
