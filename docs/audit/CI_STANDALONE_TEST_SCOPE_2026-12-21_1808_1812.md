# Odbiór CI: kontrole PR #1808–#1812 i zakres prób lokalnych

Stan odczytu: 21 grudnia 2026 r. To zapis odczytanych kontroli, nie
uruchomienie dodatkowego CI i nie instrukcja instalacji. W każdym zadaniu
sprawdzono rzeczywisty hash checkoutu w logu: drugi rodzic syntetycznego
scalenia to wskazany HEAD PR, a drzewo odpowiada dokładnie jego drzewu.
Pierwszym rodzicem checkoutów w tabeli jest `f9c6ce1`.

| PR / HEAD | Checkout z logów | Kontrole zaliczone | Zestaw podstawowy |
|---|---|---:|---|
| [#1808](https://github.com/bartoszruta26-droid/biofeedback/pull/1808) / `7cb9d2f` | `8668cc618fb3e88aa9f1a248d67bb68d6a7d5ebe` | 5/5 | [core 52/52](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50878339862/job/157043066199) |
| [#1809](https://github.com/bartoszruta26-droid/biofeedback/pull/1809) / `a53c40d` | `40893185237aa8d79fb7847bbaed507e9be90b11` | 5/5 | [core 52/52](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50880229310/job/157049607309) |
| [#1810](https://github.com/bartoszruta26-droid/biofeedback/pull/1810) / `3c3ae5c` | `4aa2ce4f01460faff7ffcf038c03ca68f2d15521` | 3/3 | [core 52/52](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50882853339/job/157058716271) |
| [#1811](https://github.com/bartoszruta26-droid/biofeedback/pull/1811) / `0418962` | `4acc41bca96f08d3b5f89fc1f95c39ac146bb32d` | 5/5 | [core 52/52](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50885142028/job/157066673811) |
| [#1812](https://github.com/bartoszruta26-droid/biofeedback/pull/1812) / `a1a1517` | `d2b8f11d2429a02f9e8a0481954f558cd6a0b6f0` | 3/3 | [core 52/52](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50885972197/job/157069570724) |

**Łącznie: 21/21 kontroli na drzewach PR.** W #1808, #1809 i #1811 logi
x86-64 oraz ARM64 pokazały osobno 52/52 w Release i 52/52 w Debug,
a sanitizer 4/4. W #1810 i #1812 kontrola WebUI pokazała po 292 testy
istniejącego zestawu. Te sumy nie są dowodem wykonania następujących prób
w CI:

- #1808: kolejność trzech kopii dziennika po czterech rotacjach.
- #1809: dwa nieprawidłowe wymiary współrzędnych rysowania w ncurses.
- #1810: osobne przypadki odpowiedzi 303 i 307 podczas zapisu WebUI.
- #1811: nowa próba wyboru fizycznego katalogu przez launcher. Kontrola
  składni launchera i budowa pakietu nie zastępują tej próby.
- #1812: dwa nowe przypadki opóźnionego kliknięcia przełącznika menu,
  sprawdzone lokalnie z atrapą DOM, nie w przeglądarce.

Uzupełnienie wcześniejszego odbioru: [core #1806](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50875995187/job/157034917803)
zakończył się wynikiem 52/52. Checkout `bc30b240645f9773a4ed3cf63e9529f72ba1cac8` odpowiada
drzewu HEAD `1b8fc32`. Tym samym w partii #1802–#1806 potwierdzono
21/21 dotychczasowych kontroli, nie uruchomienie pięciu nowych prób lokalnych.

Nie instalowano paczek ani nie testowano urządzeń. Wyniki opisują
dokładne drzewa PR; nie zastępują CI na bieżącym `main`.
