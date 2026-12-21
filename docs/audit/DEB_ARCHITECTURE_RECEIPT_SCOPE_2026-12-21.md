# Co potwierdza lokalny odbiór pliku DEB

[Weryfikator](../../tests/linux_deb_desktop_acceptance.py) czyta istniejący
plik DEB bez instalacji. `--arch amd64` lub `--arch arm64` porównuje
oczekiwanie odbiorcy z polem `Architecture` w metadanych pakietu,
nie z nazwą pliku ani z instrukcjami zapisanymi w programie.

| Pytanie odbiorcy | Co wolno potwierdzić po zaliczeniu |
| --- | --- |
| Czy pakiet deklaruje właściwą architekturę? | Pole `Architecture` jest zgodne z podanym `--arch`. |
| Czy pakiet zawiera elementy integracji pulpitu? | Program, skrót i ikona są obecne jako niepuste zwykłe pliki. Weryfikator sprawdza bit wykonywania programu i podstawowe pola skrótu. |
| Czy sam program jest skompilowany dla tej architektury? | **Tego weryfikator nie sprawdza.** Nie rozpoznaje architektury nagłówka programu; syntetyczna treść tekstowa wystarcza do sprawdzenia układu paczki. |
| Czy aplikacja uruchamia się na urządzeniu? | **Nie ustalono.** Potrzebny jest osobny wynik instalacji i uruchomienia na zgodnym urządzeniu; zielona kontrola archiwum go nie zastępuje. |

## Rzeczywiście wykonana próba

21 grudnia 2026 zweryfikowano lokalnie 3/3 zestawy z rewizji
`3f9f584f3d3c1baea02e2ea82c7e872304c183d7`:

- [Deklarowana architektura](../../tests/test_linux_deb_arch_claim.py):
  oba fikcyjne warianty, amd64 i arm64, przyjęto ze zgodnym polem i
  odrzucono przy zamienionym oczekiwaniu.
- [Zawartość pliku programu](../../tests/test_linux_deb_binary_contents.py):
  odrzucono brakujący i pusty plik. Niepusty tekst testowy przeszedł
  kontrolę obecności, ponieważ nie ma tu weryfikacji programu ELF.
- [Odczyt bez modyfikacji](../../tests/test_linux_deb_read_only.py):
  powtórzenie odbioru nie zmieniło archiwum ani katalogu próbnego.

Nie badano pobranej paczki wydania, nie instalowano programu i nie uruchamiano
sprzętu. Wynik można zapisać jako **„zgodne metadane architektury i układ
paczki”**, nie jako **„aplikacja działa na ARM64 lub x86-64”**.
