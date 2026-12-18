#!/usr/bin/env python3
"""Check the real TUI startup against an isolated, synthetic HTTP API.

Usage: python3 tests/tui_api_login_pty_regression.py /path/to/biofeedback_tui
Requires Linux and pexpect. Run only a trusted local build.
"""

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import secrets
from tempfile import TemporaryDirectory
from threading import Thread

import pexpect


def check_startup(binary: Path) -> None:
    username = "fixture-admin"
    password = "Aa1!" + secrets.token_hex(12)
    token = secrets.token_hex(32)
    successful_logins = []

    class FixtureAPI(BaseHTTPRequestHandler):
        def log_message(self, *_args):
            pass

        def reply(self, status, value):
            payload = json.dumps(value).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)

        def do_POST(self):
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if not 0 <= length <= 4096:
                    self.reply(400, {})
                    return
                body = self.rfile.read(length)
                if self.path == "/api/v1/auth/login":
                    if json.loads(body) != {"username": username, "password": password}:
                        self.reply(401, {})
                        return
                    successful_logins.append(True)
                    self.reply(200, {"access_token": token})
                elif (self.path == "/api/v1/auth/logout" and
                      self.headers.get("Authorization") == "Bearer " + token):
                    self.reply(200, {})
                else:
                    self.reply(404, {})
            except (ValueError, UnicodeError):
                self.reply(400, {})

        def do_GET(self):
            if (self.path == "/api/v1/patients" and
                    self.headers.get("Authorization") == "Bearer " + token):
                self.reply(200, {"items": []})
            else:
                self.reply(404, {})

    with TemporaryDirectory(prefix="tui-api-login-") as directory, \
            ThreadingHTTPServer(("127.0.0.1", 0), FixtureAPI) as server:
        home = Path(directory)
        worker = Thread(target=server.serve_forever, daemon=True)
        worker.start()
        child = None
        stage = "start"
        try:
            child = pexpect.spawn(
                str(binary), cwd=directory, env={
                    "PATH": "/usr/bin:/bin",
                    "HOME": directory,
                    "XDG_CONFIG_HOME": str(home / "config"),
                    "XDG_DATA_HOME": str(home / "data"),
                    "XDG_STATE_HOME": str(home / "state"),
                    "TERM": "xterm",
                    "LANG": "C.UTF-8",
                    "BIOFEEDBACK_API_URL": f"http://127.0.0.1:{server.server_port}",
                },
                encoding="utf-8", codec_errors="replace",
                dimensions=(25, 72), timeout=12,
            )
            for stage, prompt, answer in (
                ("create admin", "Nazwa administratora:", username),
                ("set password", "Nowe hasło", password),
                ("confirm password", "Powtórz hasło", password),
                ("local user", "Użytkownik:", username),
                ("local password", "Hasło:", password),
            ):
                child.expect_exact(prompt)
                child.sendline(answer)
            stage = "workspace after API login"
            child.expect(r"BIOFEEDBACK\s+/\s+TERMINAL WORKSPACE")
            if ("without QApplication" in child.before or
                    "Timers can only" in child.before):
                raise RuntimeError("Qt dispatcher warning during login")
            stage = "Escape and clean exit"
            child.send("\x1b")
            child.expect(pexpect.EOF)
            child.close()
            if child.exitstatus != 0 or len(successful_logins) != 1:
                raise RuntimeError("expected exit 0 and exactly one successful API login")
        except (pexpect.TIMEOUT, pexpect.EOF) as exc:
            # The terminal transcript may contain input. Never print it.
            raise RuntimeError(f"TUI did not reach {stage}: {type(exc).__name__}") from None
        finally:
            if child is not None and child.isalive():
                child.close(force=True)
            server.shutdown()
            worker.join(timeout=3)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help="trusted local biofeedback_tui executable")
    executable = parser.parse_args().binary.resolve(strict=True)
    check_startup(executable)
    print("TUI login, workspace and Escape exit: PASS")
