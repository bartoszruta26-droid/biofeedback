# Linux Desktop: lokalna deinstalacja pozostawia dane

Odbiór dotyczy skryptów lokalnego pakietu, nie instalatora DEB. Powtórz tylko w osobnym katalogu tymczasowym z ustawionym testowym `HOME`, bez rzeczywistych danych, sprzętu ani uprawnień administratora. Nie używaj opcji usuwania danych.

1. W testowym `HOME` umieść fikcyjny plik w `.local/share/biofeedback/data` oraz niezwiązany plik w `.local/share/applications`. Zapisz sumy kontrolne obu plików.
2. Uruchom [instalator lokalny](../../packaging/linux/install.sh) dla testowego katalogu `.local/opt/biofeedback`. Sprawdź, czy wpis `biofeedback.desktop` wskazuje na `run.sh` w tym katalogu. Ponownie porównaj sumy fikcyjnych plików.
3. Uruchom [deinstalator](../../packaging/linux/uninstall.sh) z testowym `HOME`, tym samym katalogiem instalacji i `BIOFEEDBACK_REMOVE_DATA=0`. Sprawdź osobno: katalog programu i jego wpis w menu zniknęły, a sumy obu plików kontrolnych są niezmienione.

**Wynik próby z 14.12.2026:** rzeczywiste skrypty z commitu `9dd95f7` wykonano dwukrotnie na atrapach plików w tymczasowym katalogu. W obu cyklach wszystkie powyższe kontrole przeszły. Nie pobierano pakietu DEB ani nie uruchamiano programu. Wynik nie dowodzi działania menu na pulpicie ani zachowania przy żądaniu usunięcia danych.
