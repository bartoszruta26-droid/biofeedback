#!/usr/bin/env python3
"""Guard the Arduino Nano wire format and calibration-status contract."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
firmware = (root / "hx711_advanced.ino").read_text(encoding="utf-8")
serial = (root / "src/sensor/SerialCommunication.cpp").read_text(encoding="utf-8")
header = (root / "include/sensor/SerialCommunication.hpp").read_text(encoding="utf-8")
protocol = (root / "include/sensor/SerialProtocolConfig.hpp").read_text(encoding="utf-8")
parser = (root / "src/sensor/ProtocolParser.cpp").read_text(encoding="utf-8")

required_firmware = [
    "#define HX711_DT_PIN  2",
    "#define HX711_SCK_PIN 3",
    "#define SERIAL_BAUD_RATE 115200",
    "struct DataPacket",
    "uint32_t timestamp;",
    "int32_t value;",
    "uint8_t crc;",
    "Serial.write(0xAA);",
    "Serial.write(0x55);",
    "packet.crc = crc8(data_ptr, sizeof(DataPacket) - 1);",
    "bool is_calibrated = false;",
    'Serial.print(F("ms,CAL:"));',
    "is_calibrated ? 1 : 0",
    "strtod(buffer + 4, &end_ptr)",
    "isfinite(parsed_weight)",
    "isfinite(proposed_factor)",
    "return LONG_MIN;",
    "return INT32_MIN;  // Preserve timeout separately from a valid zero sample",
    "if (raw != LONG_MIN)",
    "if (count & 0x800000L)",
    "count |= ~0xFFFFFFL;",
]
for token in required_firmware:
    assert token in firmware, f"missing Nano firmware invariant: {token}"
assert "atof(buffer + 4)" not in firmware
assert "count ^= 0x800000" not in firmware, "HX711 samples must be sign-extended, not offset-flipped"
assert "*end_ptr == '\\t'" in firmware, "calibration parser must use a single escaped tab character"
assert "*end_ptr == '\\0'" in firmware, "calibration parser must use a single escaped NUL terminator"

assert "hasCalibratedValue" in header
# BF-064/065: the production PTY regression exercises exact field parsing
# and multi-frame correlation; keep a structural guard against front() assignment.
assert "matched->hasCalibratedValue = calibrationConfirmed;" in serial
assert "sample.timestamp == fallback.timestamp && sample.value == fallback.value" in serial
assert "samples.front().hasCalibratedValue = calibrationConfirmed;" not in serial
assert "parsedTs.ptr == token.data() + token.size()" in serial
assert "parsedRaw.ptr == rawToken.data() + rawToken.size()" in serial
assert "protocol::Crc8InitialValue" in parser
assert "protocol::Crc8Polynomial" in parser
assert "protocol::MeasurementPayloadSize" in parser
assert "protocol::MeasurementFrameSize" in parser
assert "protocol::FrameTrailerFirst" in parser
assert "protocol::FrameTrailerSecond" in parser
assert "MeasurementPayloadSize = 9" in protocol
assert "MeasurementFrameSize = 11" in protocol
assert "FrameTrailerFirst = 0xAA" in protocol
assert "FrameTrailerSecond = 0x55" in protocol
assert "NanoHx711DataPin = 2" in protocol
assert "NanoHx711ClockPin = 3" in protocol

print("HX711 Nano wire-format and calibration regression: PASS")

# BF-013–015: execute the actual freshness helper with a simulated clock.
import subprocess
import tempfile
start = firmware.index("bool sampleFresh() {")
end = firmware.index("\n}", start) + 2
helper = firmware[start:end]
source = """#include <cstdint>
#include <cassert>
uint32_t now = 0, last_sample_timestamp = 0;
bool sample_valid = false, has_new_sample = false;
constexpr uint32_t MAX_SAMPLE_AGE_MS = 100;
uint32_t millis() { return now; }
""" + helper + """
int main() {
    assert(!sampleFresh());
    sample_valid = has_new_sample = true;
    last_sample_timestamp = 0xfffffff0u;
    now = 84; assert(sampleFresh());
    now = 85; assert(!sampleFresh()); assert(!has_new_sample);
    now = last_sample_timestamp; assert(!sampleFresh());
    sample_valid = has_new_sample = true;
    last_sample_timestamp = now; assert(sampleFresh());
}
"""
with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "freshness.cpp"
    exe = Path(tmp) / "freshness"
    cpp.write_text(source, encoding="utf-8")
    subprocess.run(["c++", "-std=c++11", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
assert "if (!has_new_sample || !sampleFresh())" in firmware
assert firmware.count("if (!sampleFresh())") >= 3
print("HX711 freshness regression: PASS")

# BF-022: exercise the exact signed 24-bit ADC rail predicate.
start = firmware.index("bool calibrationRawUsable(int32_t raw) {")
end = firmware.index("\n}", start) + 2
helper = firmware[start:end]
source = """#include <cstdint>
#include <cassert>
""" + helper + """
int main() {
    assert(!calibrationRawUsable(-8388608));
    assert(!calibrationRawUsable(8388607));
    assert(!calibrationRawUsable(-8388609));
    assert(!calibrationRawUsable(8388608));
    assert(!calibrationRawUsable(INT32_MIN));
    assert(calibrationRawUsable(-8388607));
    assert(calibrationRawUsable(8388606));
    assert(calibrationRawUsable(0));
}
"""
with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "rails.cpp"
    exe = Path(tmp) / "rails"
    cpp.write_text(source, encoding="utf-8")
    subprocess.run(["c++", "-std=c++11", str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

# The absolute ADC reading, not the tare-adjusted value, determines saturation.
tare = firmware.split('strcmp(upper_buffer, "TARE")', 1)[1].split('strcmp(upper_buffer, "DATA")', 1)[0]
cal = firmware.split('strncmp(upper_buffer, "CAL:", 4)', 1)[1]
assert tare.index("!calibrationRawUsable(current_weight)") < tare.index("tare_offset = current_weight")
assert cal.index("!calibrationRawUsable(current_weight)") < cal.index("calibration_factor = proposed_factor")
assert cal.index("!tare_valid") < cal.index("calibration_factor = proposed_factor")
assert "if (!calibrationRawUsable(initial_reading))" in firmware
print("HX711 calibration rail regression: PASS")
