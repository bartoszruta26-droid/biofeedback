# Biofeedback Linux: co pozostaje po anulowaniu usuwania danych?

Ten opis dotyczy lokalnej wersji przenośnej i jej pliku [uninstall.sh](../../packaging/linux/uninstall.sh), nie pakietu DEB. Domyślne wykonanie skryptu usuwa pliki aplikacji i jej skrót; pozostawia katalog danych.

**Anulowanie pytania o dane nie cofa odinstalowania aplikacji.** W opcjonalnym trybie usuwania danych skrypt najpierw usuwa aplikację i skrót. Dopiero potem pyta o potwierdzenie dotyczące danych. Brak wejścia lub inna odpowiedź kończy przebieg kodem 1 i pozostawia dane, ale nie odtwarza usuniętej aplikacji ani skrótu.

Po anulowaniu najpierw oddzielnie sprawdź stan katalogu aplikacji, skrótu i kopii zapasowej danych. Jeśli chcesz wrócić do korzystania z Biofeedbacku, przywróć wcześniej zweryfikowaną wersję przenośną, nie ponawiaj trybu usuwania danych. Nie traktuj komunikatu „Anulowano usuwanie danych” jako potwierdzenia, że cała operacja została cofnięta.

Sprawdzono lokalnie na fikcyjnych plikach w katalogu tymczasowym: domyślne odinstalowanie zakończyło się kodem 0; brak potwierdzenia i celowo błędna odpowiedź dały kod 1. We wszystkich trzech próbach plik aplikacji i skrót zniknęły, a fikcyjny plik danych zachował treść. Nie sprawdzano plików użytkownika ani nie instalowano aplikacji.
