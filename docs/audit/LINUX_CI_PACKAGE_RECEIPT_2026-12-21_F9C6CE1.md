# Odbiór pakietów Linux z main f9c6ce1

Źródło: `f9c6ce1c7d7c441cb0970ab9d2108ca211ff3855`, zdarzenie `push` na `main`. Log każdego
zadania pokazuje dokładnie ten SHA po checkout. To pakiety powstałe po
scaleniu partii o 15:00 czasu polskiego, nie paczki z wcześniejszego `2dc8122`.

| Środowisko | Przebieg / zadanie | Release | Debug | Kontrole pakietu |
| --- | --- | --- | --- | --- |
| Ubuntu 22.04 x86-64 | [50816857674](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50816857674) / 156829022789 | 52/52 | 52/52 | Weryfikacja programu i bibliotek, zawartość DEB oraz próby instalacji i usuwania w tymczasowych katalogach runnera. |
| Debian Trixie ARM64 | [50816857769](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50816857769) / 156829023723 | 52/52 | 52/52 | Natywny runner ARM64, kontrola pliku ELF aarch64 oraz architektury i zawartości DEB. |

| Plik wewnątrz artefaktu | SHA-256 zewnętrznego ZIP-a |
| --- | --- |
| [Przenośny TAR.GZ x86-64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50816857674/artifacts/17445816293) | `82643c1eb6f3b2f63a1c0ef35d4ae232ec9046162d4cb1840df02aca3e4b35ee` |
| [DEB amd64](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50816857674/artifacts/17445556693) | `914ea77b27f85faf1bae1cb728c090b4b5bb2f7ddceed53e80bc4d0ef1b9d704` |
| [DEB ARM64 (Debian Trixie, Raspberry Pi)](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50816857769/artifacts/17446070813) | `429241901624fd923b60e71fae6826356c1ab1a259e460effade90a783186302` |

Numer i SHA-256 każdego artefaktu w API GitHub są identyczne z wartościami
z logu przesyłania. To nie jest suma wypakowanego DEB ani TAR.GZ. Pobrania
są ważne do **4 stycznia 2027, około 15:14 czasu polskiego**. W tym
odbiorze nie pobierano ponownie ZIP-ów do lokalnego przeliczenia sum.

Na tym samym SHA pomyślnie zakończyły się również trzy pozostałe
kontrole: CTest core (52/52), ASan/UBSan (4/4) i kontrola prywatności logów.
Bez instalacji na urządzeniu użytkownika, testów czujników i oceny klinicznej.
