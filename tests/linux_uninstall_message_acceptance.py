"""Run the Linux uninstaller only against disposable synthetic files."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "packaging/linux/uninstall.sh"


def run(mode, answer, expected_code, keep_data, message):
    with tempfile.TemporaryDirectory(prefix="biofeedback-uninstall-test-") as work:
        home = Path(work).resolve()
        installation = home / ".local/opt/biofeedback"
        data = home / ".local/share/biofeedback/data"
        shortcut = home / ".local/share/applications/biofeedback.desktop"
        for directory in (installation, data, shortcut.parent):
            directory.mkdir(parents=True)
        marker = data / "synthetic.txt"
        marker.write_text("fixture only", encoding="utf-8")
        shortcut.write_text("fixture shortcut", encoding="utf-8")
        env = {"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C",
               "BIOFEEDBACK_REMOVE_DATA": mode}
        result = subprocess.run(["bash", str(SCRIPT)], cwd=home, env=env,
                                input=answer, text=True, encoding="utf-8",
                                capture_output=True, timeout=10)
        assert result.returncode == expected_code, result
        assert data.exists() == keep_data, result
        if keep_data:
            assert marker.read_text(encoding="utf-8") == "fixture only"
        assert not installation.exists() and not shortcut.exists(), result
        assert message in result.stdout, result.stdout
        if not keep_data:
            assert "pozostawiono bez zmian" not in result.stdout, result.stdout


run("0", "", 0, True, "Dane pacjentów pozostawiono bez zmian.")
run("1", "ANULUJ\n", 1, True, "Anulowano usuwanie danych.")
run("1", "USUŃ DANE POMIAROWE\n", 0, False, "Usunięto pliki aplikacji i dane Biofeedback.")
print("Three synthetic uninstall outcomes and messages verified.")

def missing_data():
    with tempfile.TemporaryDirectory(prefix="biofeedback-uninstall-missing-") as work:
        home = Path(work).resolve()
        installation = home / ".local/opt/biofeedback"
        installation.mkdir(parents=True)
        env = {"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C",
               "BIOFEEDBACK_REMOVE_DATA": "1"}
        result = subprocess.run(["bash", str(SCRIPT)], cwd=home, env=env,
                                input="", text=True, encoding="utf-8",
                                capture_output=True, timeout=10)
        assert result.returncode == 1, result
        assert "katalog danych nie istnieje" in result.stderr, result
        assert "Usunięto pliki aplikacji i dane Biofeedback." not in result.stdout, result
        assert not installation.exists(), result


missing_data()
print("Missing data directory is not reported as successful deletion.")
