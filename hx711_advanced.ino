/*
 * Advanced Arduino HX711 Scale with High-Speed Serial, Watchdog, Pseudo-threading, CRC
 * 
 * Features:
 * - Max serial throughput (115200 baud)
 * - Hardware watchdog timer
 * - Cooperative pseudo-threading (non-blocking multitasking)
 * - CRC-8 checksum for data integrity
 * - Tare command via serial
 * - Binary data transmission at 80Hz with timestamp, value, CRC
 * - Device identification on command
 * 
 * Connections:
 * HX711      Arduino Nano/Uno
 * VCC   ---> 5V (or 3.3V)
 * GND   ---> GND
 * DT    ---> D2 (Data)
 * SCK   ---> D3 (Clock)
 * 
 * Commands (send via Serial):
 * - "ID" or "id": Get device identification
 * - "TARE" or "tare": Tare the scale
 * - "DATA" or "data": Request binary data packet
 * - "CONT" or "cont": Toggle continuous data mode
 * - "STOP" or "stop": Stop continuous mode
 */

#include <avr/wdt.h>  // Hardware Watchdog Timer
#include <util/crc16.h> // CRC utilities
#include <math.h>
#include <limits.h>

// Pin definitions
#define HX711_DT_PIN  2   // Data pin (canonical Nano pin map)
#define HX711_SCK_PIN 3   // Clock pin (canonical Nano pin map)
#define HX711_RATE_PIN A0  // Connect HX711 RATE pad to Nano A0; HIGH selects 80 SPS

// Number of samples for averaging (1 sample for 80Hz output)
#define HX711_SAMPLES 1

// Serial baud rate for maximum throughput
#define SERIAL_BAUD_RATE 115200

// Binary packet structure
#pragma pack(push, 1)
struct DataPacket {
    uint32_t timestamp;  // Milliseconds since start
    int32_t value;       // Averaged HX711 reading
    uint8_t crc;         // CRC-8 checksum
};
#pragma pack(pop)

// Global variables
volatile bool hx711_data_ready = false;
volatile unsigned long last_hx711_read = 0;
int32_t current_weight = 0;
int32_t tare_offset = 0;
bool tare_valid = false;
bool continuous_mode = false;
// Publish each successful HX711 conversion at most once.
bool has_new_sample = false;
uint32_t last_sample_timestamp = 0;
bool sample_valid = false;
constexpr uint32_t MAX_SAMPLE_AGE_MS = 100;

// The signed 24-bit HX711 endpoint codes indicate ADC saturation.
// Check the absolute ADC reading, never the tare-adjusted difference.
bool calibrationRawUsable(int32_t raw) {
    return raw > -8388608L && raw < 8388607L;
}

bool sampleFresh() {
    // Latch expiry so a disconnected converter cannot become fresh after rollover.
    if (sample_valid && static_cast<uint32_t>(millis() - last_sample_timestamp) > MAX_SAMPLE_AGE_MS) {
        sample_valid = false;
        has_new_sample = false;
    }
    return sample_valid;
}

// Pseudo-thread timing
unsigned long thread_timer_hx711 = 0;
unsigned long thread_timer_serial = 0;
unsigned long thread_timer_watchdog = 0;

#define HX711_THREAD_INTERVAL 1     // Poll ready flag every 1ms; converter outputs at 80 SPS
#define SERIAL_THREAD_INTERVAL 5    // Check serial every 5ms
#define WATCHDOG_THREAD_INTERVAL 500 // Feed watchdog every 500ms

// Device identification
const char DEVICE_ID[] = "HX711-SCALE-V1.0";
const char DEVICE_NAME[] = "Advanced HX711 Weight Scale";

// Calibration factor (grams per raw unit) - to be calibrated
float calibration_factor = 1.0f;
bool is_calibrated = false;

// Forward declarations
void setupWatchdog();
void feedWatchdog();
void resetWatchdog();
long readHX711Raw();
int32_t readHX711Averaged(int samples);
void processSerialCommand();
bool sendBinaryData();
void sendDeviceID();
void calculateCRC(uint8_t *data, size_t len, uint8_t *crc);
uint8_t crc8(const uint8_t *data, size_t length);

// ============================================================
// HARDWARE WATCHDOG FUNCTIONS
// ============================================================

void setupWatchdog() {
    // Disable interrupts during configuration
    cli();
    
    // Reset watchdog
    wdt_reset();
    
    // Configure watchdog timer
    // Set WDTCSR register for 1 second timeout
    WDTCSR |= (1 << WDCE) | (1 << WDE);  // Enable change flag
    WDTCSR = (1 << WDE) | (1 << WDIE) | (1 << WDP3) | (1 << WDP0);  // 1s timeout, interrupt mode
    
    // Enable interrupts
    sei();
}

void feedWatchdog() {
    wdt_reset();
}

// Watchdog Timer Interrupt Service Routine
ISR(WDT_vect) {
    // Watchdog interrupt - just reset and continue
    // This prevents system reset while allowing us to detect hangs
    static volatile uint8_t wdt_count = 0;
    wdt_count++;
}

void resetWatchdog() {
    // Force system reset using watchdog
    cli();
    WDTCSR |= (1 << WDCE) | (1 << WDE);
    WDTCSR = (1 << WDE);  // System reset mode, no interrupt
    while(1);  // Wait for reset
}

// ============================================================
// HX711 FUNCTIONS
// ============================================================

long readHX711Raw() {
    long count = 0;
    bool data_ready = false;
    
    // Wait for data ready (DT pin goes LOW)
    pinMode(HX711_DT_PIN, INPUT);
    
    const unsigned long wait_started_at = millis();
    while (digitalRead(HX711_DT_PIN) == HIGH) {
        // Subtraction-based timeout remains correct across millis() rollover.
        if (millis() - wait_started_at >= 100UL) {
            return LONG_MIN;  // Explicit timeout sentinel; zero is a valid signed sample
        }
        feedWatchdog();
    }
    
    // Send 24 clock pulses to read data
    pinMode(HX711_SCK_PIN, OUTPUT);
    digitalWrite(HX711_SCK_PIN, LOW);
    // HX711 RATE=HIGH selects 80 samples/second (RATE=LOW is only 10 SPS).
    // Wire the module's RATE pad to Nano A0; do not average multiple conversions.
    pinMode(HX711_RATE_PIN, OUTPUT);
    digitalWrite(HX711_RATE_PIN, HIGH);
    
    for (uint8_t i = 0; i < 24; i++) {
        digitalWrite(HX711_SCK_PIN, HIGH);
        delayMicroseconds(1);
        count = count << 1;
        digitalWrite(HX711_SCK_PIN, LOW);
        delayMicroseconds(1);
        if (digitalRead(HX711_DT_PIN)) {
            count++;
        }
    }
    
    // Send 25th pulse to set channel for next reading (Channel A, gain 128)
    digitalWrite(HX711_SCK_PIN, HIGH);
    delayMicroseconds(1);
    digitalWrite(HX711_SCK_PIN, LOW);
    delayMicroseconds(1);
    
    // Sign-extend the 24-bit two's-complement sample to 32 bits.
    // Flipping the sign bit would produce an unsigned offset-binary value.
    if (count & 0x800000L) {
        count |= ~0xFFFFFFL;
    }
    
    return count;
}

int32_t readHX711Averaged(int samples) {
    // Read single sample for 80Hz output (no averaging needed)
    long reading = readHX711Raw();
    feedWatchdog();
    
    if (reading == LONG_MIN) {
        return INT32_MIN;  // Preserve timeout separately from a valid zero sample
    }
    return static_cast<int32_t>(reading);
}

// ============================================================
// CRC FUNCTIONS
// ============================================================

uint8_t crc8(const uint8_t *data, size_t length) {
    uint8_t crc = 0xFF;  // Initial value
    
    while (length--) {
        crc ^= *data++;
        for (uint8_t i = 0; i < 8; i++) {
            if (crc & 0x80) {
                crc = (crc << 1) ^ 0x07;  // CRC-8 polynomial: x^8 + x^2 + x + 1
            } else {
                crc <<= 1;
            }
        }
    }
    
    return crc;
}

void calculateCRC(uint8_t *data, size_t len, uint8_t *crc) {
    *crc = crc8(data, len);
}

// ============================================================
// SERIAL COMMUNICATION FUNCTIONS
// ============================================================

void sendDeviceID() {
    Serial.print(F("DEVICE:"));
    Serial.println(DEVICE_NAME);
    Serial.print(F("ID:"));
    Serial.println(DEVICE_ID);
    Serial.print(F("FW:1.0"));
    Serial.print(F(",BR:"));
    Serial.println(SERIAL_BAUD_RATE);
    Serial.println(F("OK"));
}

void sendForceReadout() {
    if (!sampleFresh()) {
        Serial.println(F("ERR,STALE_SAMPLE"));
        return;
    }
    // Send human-readable force value in grams
    int32_t raw_value = current_weight - tare_offset;
    float force_grams = raw_value * calibration_factor;
    
    Serial.print(F("FORCE:"));
    Serial.print(force_grams, 2);
    Serial.print(F("g,RAW:"));
    Serial.print(raw_value);
    Serial.print(F(",TS:"));
    Serial.print(last_sample_timestamp);
    Serial.print(F("ms,CAL:"));
    Serial.println(is_calibrated ? 1 : 0);
}

bool sendBinaryData() {
    if (!has_new_sample || !sampleFresh()) {
        return false;
    }
    DataPacket packet;
    // Timestamp and value belong to the same successful HX711 acquisition.
    packet.timestamp = last_sample_timestamp;
    packet.value = current_weight - tare_offset;
    
    // Calculate CRC over timestamp and value (exclude CRC byte itself)
    uint8_t *data_ptr = (uint8_t *)&packet;
    packet.crc = crc8(data_ptr, sizeof(DataPacket) - 1);
    
    // Send binary packet
    Serial.write((uint8_t *)&packet, sizeof(DataPacket));
    
    // Send end marker for framing
    Serial.write(0xAA);
    Serial.write(0x55);
    has_new_sample = false;
    return true;
}

void processSerialCommand() {
    static char buffer[32];
    static uint8_t buffer_index = 0;
    
    while (Serial.available()) {
        char c = Serial.read();
        
        // Handle newline or carriage return as command terminator
        if (c == '\n' || c == '\r') {
            buffer[buffer_index] = '\0';
            
            if (buffer_index > 0) {
                // Convert to uppercase for comparison
                char upper_buffer[32];
                for (uint8_t i = 0; i < buffer_index && i < 31; i++) {
                    upper_buffer[i] = (buffer[i] >= 'a' && buffer[i] <= 'z') ? 
                                      buffer[i] - 32 : buffer[i];
                    upper_buffer[i+1] = '\0';
                }
                
                // Process commands
                if (strcmp(upper_buffer, "ID") == 0 || strcmp(upper_buffer, "WHOAMI") == 0) {
                    sendDeviceID();
                }
                else if (strcmp(upper_buffer, "TARE") == 0 || strcmp(upper_buffer, "CALZERO") == 0) {
                    if (!sampleFresh()) {
                        Serial.println(F("ERR,STALE_SAMPLE"));
                        buffer_index = 0;
                        continue;
                    }
                    if (!calibrationRawUsable(current_weight)) {
                        Serial.println(F("ERR,ADC_SATURATED"));
                        buffer_index = 0;
                        continue;
                    }
                    Serial.println(F("Taring..."));
                    tare_offset = current_weight;
                    tare_valid = true;
                    Serial.println(F("Tare set!"));
                }
                else if (strcmp(upper_buffer, "DATA") == 0 || strcmp(upper_buffer, "READ") == 0) {
                    if (sendBinaryData()) {
                        sendForceReadout();
                        Serial.println(F("[DATA_SENT]"));
                    } else {
                        Serial.println(F("ERR,NO_NEW_SAMPLE"));
                    }
                }
                else if (strcmp(upper_buffer, "FORCE") == 0) {
                    sendForceReadout();
                }
                else if (strcmp(upper_buffer, "CONT") == 0) {
                    continuous_mode = true;
                    Serial.println(F("Continuous mode ON"));
                }
                else if (strcmp(upper_buffer, "STOP") == 0) {
                    continuous_mode = false;
                    Serial.println(F("Continuous mode OFF"));
                }
                else if (strcmp(upper_buffer, "RESET") == 0) {
                    Serial.println(F("Resetting..."));
                    delay(100);
                    resetWatchdog();
                }
                else if (strncmp(upper_buffer, "CAL:", 4) == 0) {
                    if (!sampleFresh()) {
                        Serial.println(F("ERR,STALE_SAMPLE"));
                        buffer_index = 0;
                        continue;
                    }
                    if (!calibrationRawUsable(current_weight)) {
                        Serial.println(F("ERR,ADC_SATURATED"));
                        buffer_index = 0;
                        continue;
                    }
                    if (!tare_valid) {
                        Serial.println(F("ERR,TARE_REQUIRED"));
                        buffer_index = 0;
                        continue;
                    }
                    // Calibration command: CAL:<known_weight_in_grams>.
                    // Parse the entire numeric field and reject NaN/Inf/trailing text.
                    char *end_ptr = nullptr;
                    const double parsed_weight = strtod(buffer + 4, &end_ptr);
                    while (end_ptr && (*end_ptr == ' ' || *end_ptr == '\t')) ++end_ptr;
                    const float known_weight = static_cast<float>(parsed_weight);
                    if (end_ptr != buffer + 4 && end_ptr && *end_ptr == '\0' &&
                        isfinite(parsed_weight) && parsed_weight > 0.0 &&
                        isfinite(known_weight) && known_weight > 0.0f) {
                        const int32_t raw_value = current_weight - tare_offset;
                        if (raw_value != 0) {
                            const float proposed_factor = known_weight / static_cast<float>(raw_value);
                            if (isfinite(proposed_factor) && proposed_factor != 0.0f) {
                                calibration_factor = proposed_factor;
                                is_calibrated = true;
                                Serial.print(F("Calibrated! Factor:"));
                                Serial.println(calibration_factor, 6);
                            } else {
                                Serial.println(F("Error: invalid calibration factor"));
                            }
                        } else {
                            Serial.println(F("Error: zero reading"));
                        }
                    } else {
                        Serial.println(F("Error: invalid weight"));
                    }
                }
                else {
                    Serial.print(F("Unknown:"));
                    Serial.println(buffer);
                    Serial.println(F("Cmds:ID,TARE,DATA,FORCE,CONT,STOP,CAL:<g>,RESET"));
                }
            }
            
            buffer_index = 0;
        }
        else if (buffer_index < 31) {
            buffer[buffer_index++] = c;
        }
    }
}

// ============================================================
// PSEUDO-THREADING (Cooperative Multitasking)
// ============================================================

// Thread: HX711 Reader - poll readiness at 1ms; RATE=HIGH configures 80 physical SPS.
void threadHX711() {
    if (millis() - thread_timer_hx711 >= HX711_THREAD_INTERVAL) {
        thread_timer_hx711 = millis();
        
        // Check if HX711 is ready
        pinMode(HX711_DT_PIN, INPUT);
        if (digitalRead(HX711_DT_PIN) == LOW) {
            // Read only when the converter reports a completed sample.
            long raw = readHX711Raw();
            if (raw != LONG_MIN) {
                current_weight = static_cast<int32_t>(raw);
                last_sample_timestamp = millis();
                has_new_sample = true;
                sample_valid = true;
            } else {
                sample_valid = false;
                has_new_sample = false;
            }
        }
    }
}

// Thread: Serial Command Processor
void threadSerial() {
    if (millis() - thread_timer_serial >= SERIAL_THREAD_INTERVAL) {
        thread_timer_serial = millis();
        processSerialCommand();
    }
}

// Thread: Watchdog Feeder
void threadWatchdog() {
    if (millis() - thread_timer_watchdog >= WATCHDOG_THREAD_INTERVAL) {
        thread_timer_watchdog = millis();
        feedWatchdog();
    }
}

// Thread: Continuous Data Sender - sends at 80Hz
void threadContinuousData() {
    // Continuous mode emits binary frames only. Do not append the human-readable
    // FORCE/RAW/CAL status line to every frame: it doubles serial traffic and
    // makes a line-oriented host parser mistake binary payload for text.
    if (continuous_mode && has_new_sample) {
        sendBinaryData();
    }
}

// ============================================================
// ARDUINO SETUP AND LOOP
// ============================================================

void setup() {
    // Initialize pins
    pinMode(HX711_DT_PIN, INPUT);
    pinMode(HX711_SCK_PIN, OUTPUT);
    digitalWrite(HX711_SCK_PIN, LOW);
    
    // Initialize Serial at maximum baud rate
    Serial.begin(SERIAL_BAUD_RATE);
    while (!Serial) {
        ;  // Wait for serial port to connect (needed for some boards)
    }
    
    // Setup hardware watchdog
    setupWatchdog();
    
    // Initial delay for stabilization
    delay(100);
    
    // Perform initial HX711 reading
    Serial.println(F("Initializing HX711..."));
    
    // Take multiple readings to stabilize
    for (int i = 0; i < 10; i++) {
        readHX711Averaged(10);
        delay(10);
        feedWatchdog();
    }
    
    // Set initial tare offset
    const int32_t initial_reading = readHX711Averaged(HX711_SAMPLES);
    if (initial_reading == INT32_MIN) {
        current_weight = 0;
        tare_offset = 0;
        Serial.println(F("ERR,HX711_NOT_READY"));
    } else if (!calibrationRawUsable(initial_reading)) {
        Serial.println(F("ERR,ADC_SATURATED"));
    } else {
        current_weight = initial_reading;
        tare_offset = initial_reading;
        tare_valid = true;
        last_sample_timestamp = millis();
        has_new_sample = true;
        sample_valid = true;
    }
    
    Serial.println(F("System Ready!"));
    Serial.println(F("Send 'ID' for device info, 'TARE' to zero"));
    Serial.println(F("Send 'FORCE' for force readout, 'DATA' for binary+readout"));
    Serial.println(F("Send 'CONT' for continuous mode, 'STOP' to disable"));
    Serial.println(F("Send 'CAL:<grams>' to calibrate (e.g., CAL:100.0)"));
    Serial.println();
}

void loop() {
    // Cooperative multitasking - run all pseudo-threads
    threadHX711();
    sampleFresh();
    threadSerial();
    threadWatchdog();
    threadContinuousData();
    
    // Main watchdog feed (safety net)
    feedWatchdog();
    
    // Small delay to prevent CPU hogging
    delayMicroseconds(100);
}
