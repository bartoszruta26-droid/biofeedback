# Desktop: wyjście przy wstrzymanym treningu

To scenariusz wyłącznie dla lokalnej instancji z **symulowanym** stanem
wstrzymanego treningu. Jeśli środowisko testowe nie umie ustawić tego stanu
bez rzeczywistej sesji, oznacz próbę jako niewykonaną. Nie podłączaj sprzętu.

1. Wybierz klawiaturą **Aplikacja → Zakończ**. Wstrzymany trening ma powodować
   pojawienie się potwierdzenia, mimo że aktualnie nie trwa odliczanie.
2. Sprawdź, czy domyślną odpowiedzią jest **Nie**, a następnie zatwierdź tę
   odpowiedź klawiszem **Enter**. Okno pozostaje otwarte, a testowy stan
   treningu nadal jest wstrzymany. Zanotuj, gdzie wraca fokus.
3. W osobnym przebiegu powtórz próbę przyciskiem zamykania głównego okna.
   Sprawdź ten sam komunikat i zachowanie po **Nie**. Nie zatwierdzaj
   zakończenia przy otwartej rzeczywistej sesji.

Zapisz wersję Qt, sposób wywołania i domyślny przycisk. W
[kodzie okna](../../src/gui/MainWindow.cpp) oba wejścia prowadzą do
`closeEvent`; odpowiedź inna niż **Tak** odrzuca zdarzenie przed
zapisem ustawień okna. Nie wykonano próby na działającym Qt.
