# Jak jednoznacznie wskazać testowaną wersję klienta

Przed próbą zapisz osobno widoczną wersję programu i źródło kompilacji.
Identyczne napisy nie dowodzą, że uruchamiasz ten sam commit.

| Klient | Gdzie odczytać etykietę | Czego nie wynika z tej etykiety |
| --- | --- | --- |
| Desktop | **Pomoc → O aplikacji**. Numer jest wbudowany w uruchomiony plik. | Numer nie zastępuje SHA ani identyfikatora artefaktu użytego w próbie. |
| TUI | Uruchom `biofeedback_tui --version` z tej samej ścieżki, z której uruchamiasz klienta. | Polecenie nie wchodzi do menu i nie potwierdza działania klawiatury ani terminala. |
| WebUI | Stopka pokazuje tekst zapisany w HTML: **Wersja rozwojowa 0.1.0**. | Tekst stopki nie potwierdza, że przeglądarka otrzymała aktualny zestaw HTML, JS i CSS. |

Dla Desktop i TUI porównaj pochodzenie uruchamianego artefaktu z
konkretną kompilacją. Dla lokalnej próby WebUI zanotuj SHA katalogu
serwowanych plików i upewnij się, że to ten katalog testuje przeglądarka.
Jeżeli pliki pochodzą z różnych wersji lub nie znasz ich pochodzenia,
zapisz **SHA niepotwierdzony** zamiast przypisywać wynik do aktualnego
`main`. Testuj bez prawdziwych danych i bez sprzętu.

Podstawa: [Desktop](../../src/gui/MainWindow.cpp),
[TUI](../../src/tui/main.cpp) i [stopka WebUI](../../platforms/webui/index.html).
[Strategia testów interfejsów](GUI_TEST_STRATEGY.md) opisuje, co faktycznie
potwierdzają poszczególne kontrole. Wskazania etykiet sprawdzono źródłowo,
bez uruchamiania klientów.
