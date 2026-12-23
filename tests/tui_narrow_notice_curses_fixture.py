"""Use real curses/PTY output for the extracted ASCII narrow notice.

This is a presentation fixture, not the C++ application or its keyboard handler.
"""
import curses
import fcntl
import os
from pathlib import Path
import pty
import re
import struct
import subprocess
import sys
import termios

SOURCE = Path(__file__).resolve().parents[1] / "src/tui/main.cpp"


def fixture(screen):
    source = SOURCE.read_text(encoding="utf-8")
    limits = dict((name, int(value)) for name, value in
                  re.findall(r"kMinimum(Rows|Columns) = (\d+);", source))
    branch = re.findall(
        r'(if \(LINES < kMinimumRows \|\| COLS < kMinimumColumns\) \{\n'
        r'(?=[ \t]*drawText\(0, 0,)[^}]+})', source)
    assert len(branch) == 1
    messages = re.findall(r'drawText\((\d+), 0, "([^"]+)"\);', branch[0])
    assert [int(row) for row, _ in messages] == [0, 1, 2]
    assert all(text.isascii() for _, text in messages)
    assert 'if (!exitWarning.empty()) drawText(2, 0,' in branch[0]
    rows, cols = limits["Rows"], limits["Columns"]
    for h, w, pending in ((rows, cols, True), (rows - 1, cols, True),
                          (rows, cols - 1, False), (10, 20, True),
                          (rows, cols, False)):
        fcntl.ioctl(sys.stdin.fileno(), termios.TIOCSWINSZ, struct.pack("HHHH", h, w, 0, 0))
        assert os.get_terminal_size(sys.stdin.fileno()) == os.terminal_size((w, h))
        curses.resizeterm(h, w)
        assert screen.getmaxyx() == (h, w)
        screen.erase()
        narrow = h < rows or w < cols
        expected = []
        if narrow:
            for index, (_, message) in enumerate(messages[:3 if pending else 2]):
                # The exact C++ notice is ASCII; clip to available columns.
                visible = message[:w]
                screen.addnstr(index, 0, message, w)
                expected.append(visible)
        else:
            screen.addstr(0, 0, "NORMAL-FIXTURE")
            expected.append("NORMAL-FIXTURE")
        screen.refresh()
        for row in range(3):
            actual = screen.instr(row, 0, w).decode("ascii").rstrip()
            assert actual == (expected[row] if row < len(expected) else ""), (h, w, row, actual)
    print("screen fixture complete", file=sys.stderr)


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--child":
        curses.wrapper(fixture)
        return
    master, slave = pty.openpty()
    try:
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 25, 72, 0, 0))
        process = subprocess.Popen([sys.executable, __file__, "--child"],
                                   stdin=slave, stdout=slave, stderr=slave,
                                   env=dict(os.environ, TERM="xterm"))
        os.close(slave)
        slave = None
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise
        output = bytearray()
        while True:
            try:
                chunk = os.read(master, 8192)
            except OSError as error:
                if error.errno == 5:  # Linux PTY master after child closes slave
                    break
                raise
            if not chunk:
                break
            output.extend(chunk)
        assert process.returncode == 0, output.decode("utf-8", errors="replace")
        assert b"screen fixture complete" in output
        assert b"Powieksz terminal" in output and b"NORMAL-FIXTURE" in output
    finally:
        if slave is not None:
            os.close(slave)
        os.close(master)
    print("5 real curses screen states; extracted ASCII notice only")


if __name__ == "__main__":
    main()
