#!/usr/bin/env python3
"""Regression guard for the production serial command input boundary."""

from pathlib import Path

source = Path("src/sensor/SerialCommunication.cpp").read_text(encoding="utf-8")
start = source.find("std::string SerialCommunication::sendCommand(")
end = source.find("\nbool SerialCommunication::sendRawData(", start)
if start < 0 or end < 0:
    raise SystemExit("sendCommand implementation not found")
body = source[start:end]

required = (
    "MaxCommandLength = 128",
    "cmd.empty()",
    "cmd.size() > MaxCommandLength",
    'cmd.find_first_of("\\r\\n")',
    "cmd.find('\\0')",
    "ch < 0x20 || ch > 0x7e",
    'm_impl->setLastError("Rejected invalid serial command")',
)
positions = {item: body.find(item) for item in required}
missing = [item for item, position in positions.items() if position < 0]
if missing:
    raise SystemExit("Missing serial command validation: " + ", ".join(missing))

write_position = body.find("writeToPort(")
if write_position < 0:
    raise SystemExit("Serial write call not found")
late_checks = [item for item, position in positions.items() if position >= write_position]
if late_checks:
    raise SystemExit("Validation must precede serial write: " + ", ".join(late_checks))

if "MaxResponseBytes = 4096" not in body:
    raise SystemExit("Serial command response must remain bounded")
# BF-067: retain the public 2s default, but allow a validated caller budget.
if "return sendCommandWithTimeout(cmd, waitForResponse, 2000);" not in body:
    raise SystemExit("Public serial command default response timeout changed")
if "std::chrono::steady_clock::now() +" not in body or "std::chrono::milliseconds(timeoutMs)" not in body:
    raise SystemExit("Serial command response must retain a bounded monotonic timeout")
if body.find("if (timeoutMs < 0)") < 0 or body.find("if (timeoutMs < 0)") >= write_position:
    raise SystemExit("Negative response timeout must be rejected before transmission")
if 'sendCommandWithTimeout("ID", true, timeout)' not in source:
    raise SystemExit("Identification must forward the requested response timeout")

print("Serial command validation and bounded I/O policy passed.")

# BF-070: nonpositive attempts must be rejected before scanning any port.
auto_connect = source[source.index("bool SerialCommunication::autoConnect("):
                      source.index("ArduinoInfo SerialCommunication::getArduinoInfo(")]
guard = auto_connect.find("if (maxAttempts <= 0)")
scan = auto_connect.find("scanAvailablePorts()")
if guard < 0 or scan < 0 or guard >= scan or "while (maxAttempts <= 0 ||" in auto_connect:
    raise SystemExit("BF-070: automatic port discovery must require a finite positive attempt count")
if "if (attempt < maxAttempts)" not in auto_connect:
    raise SystemExit("BF-070: no retry sleep after final failed attempt")
