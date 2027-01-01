# Odbiór pakietów Linux x86-64 z main 9268c6b

Sprawdzono cztery zakończone [przebiegi main](https://github.com/bartoszruta26-droid/biofeedback/actions) dla
commitu [`9268c6b6d644a68bcdc3fa3a32107d980a243e33`](https://github.com/bartoszruta26-droid/biofeedback/commit/9268c6b6d644a68bcdc3fa3a32107d980a243e33). Każdy log potwierdza checkout
tego commitu. [Budowa Linux x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50886558130/job/157071634468) zaliczyła
52/52 testy w Release i 52/52 w Debug. Osobno core 52/52, WebUI 292/292
i kontrola prywatności zakończona powodzeniem. Nie uruchomiono dodatkowego CI.

| Pakiet (ZIP GitHub) | SHA-256 ZIP | Ważny do (UTC) |
|---|---|---|
| [biofeedback-linux-x86_64-ubuntu22.04](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50886558130/artifacts/17475919420) | `57149e694c94de28f6de32fe4e410372a41ad8993342b18725a1cdffaeef1b7f` | 2027-01-04 20:15:39 |
| [biofeedback-linux-deb](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50886558130/artifacts/17474999420) | `5b5a327da0e75b2869a3cf64084dc376cfbf76a3f5f2a32a22045dc8259794b1` | 2027-01-04 20:15:38 |

Identyfikatory i skróty z logów przesłania zgadzają się z metadanymi
GitHub. To skróty **zewnętrznych ZIP-ów**, nie plików DEB ani TAR.GZ
znajdujących się w środku. Nie pobierano ponownie ZIP-ów. CPack potwierdził
nazwę `biofeedback_1.0.0_amd64.deb` oraz architekturę `amd64`.
Przenośny pakiet przeszedł próbę instalacji i usunięcia w tymczasowym
katalogu domowym w CI. Nie instalowano żadnej paczki na sprzęcie użytkownika.

Dla tego commitu nie zaobserwowano osobnego przebiegu pakowania ARM64.
Poprzednie paczki Raspberry Pi z `f9c6ce1` pozostają innym wynikiem
i nie są pakietami z tego commitu. Zielony zestaw główny nie potwierdza
automatycznie uruchomienia każdego nowego pliku testowego.
