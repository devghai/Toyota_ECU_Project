/*
  TEST 3: ISO 9141-2 5-baud init (0x33) + listen for 0x55 sync

  Wiring:
    ESP32 GPIO17 (TX2) -> ISO9141 Click RX
    ESP32 GPIO16 (RX2) <- ISO9141 Click TX
    GND
    Click VCC SEL = 3V3
    Car OBD:
      Pin 7 -> Click K
      Pin 4/5 -> GND

  Notes:
  - We bit-bang 0x33 at 5 baud (200 ms/bit) on TX pin.
  - Then we start Serial2 at 10400 and wait for ECU bytes.
*/

#include <Arduino.h>

static const int K_TX_PIN = 17;   // ESP32 TX2
static const int K_RX_PIN = 16;   // ESP32 RX2

HardwareSerial KSerial(2);

// ISO 9141 5-baud timing: 200 ms per bit
static const uint32_t BIT_US = 200000; // 200,000 microseconds = 200 ms

// Drive line "idle" HIGH (K-line idle is recessive/high)
static inline void lineIdleHigh() {
  pinMode(K_TX_PIN, OUTPUT);
  digitalWrite(K_TX_PIN, HIGH);
}

// Send one bit with fixed timing (LSB first, start/stop handled outside)
static inline void sendBit(bool bitVal) {
  digitalWrite(K_TX_PIN, bitVal ? HIGH : LOW);
  delayMicroseconds(BIT_US);
}

// 5-baud init byte: start bit (0), 8 data bits LSB-first, stop bit (1)
void send5BaudByte(uint8_t b) {
  // Ensure line idle high before start
  digitalWrite(K_TX_PIN, HIGH);
  delay(300); // small guard time

  // Start bit
  sendBit(false);

  // Data bits (LSB first)
  for (int i = 0; i < 8; i++) {
    bool bitVal = (b >> i) & 0x01;
    sendBit(bitVal);
  }

  // Stop bit (at least 1 bit time high)
  sendBit(true);

  // Inter-byte guard (not strictly needed since only one byte)
  delay(300);
}

void flushKSerial() {
  while (KSerial.available()) (void)KSerial.read();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n=== TEST 3: ISO9141 5-baud init + wait for 0x55 ===");
  Serial.println("Make sure K-line is connected (OBD pin 7 -> K) and grounds are common.");
  Serial.println("You can keep ESP32 on USB power for this test.");

  // Put TX pin in idle high state
  lineIdleHigh();

  // IMPORTANT: do NOT have UART actively driving TX during bit-bang
  // (Serial2 isn't started yet, so we're safe.)
}

void loop() {
  // 1) Idle high for a bit (some ECUs want quiet time)
  Serial.println("\n[1] Idling line HIGH for 2 seconds...");
  lineIdleHigh();
  delay(4000);

  // 2) Send 5-baud init address (0x33)
  Serial.println("[2] Sending 5-baud init byte 0x33...");
  send5BaudByte(0x33);
  Serial.println("5-baud byte sent");

  // 3) Switch to 10400 baud and listen
  Serial.println("[3] Starting UART at 10400 and waiting for ECU...");
  KSerial.begin(10400, SERIAL_8N1, K_RX_PIN, K_TX_PIN);
  Serial.println("UART 10400 started");

  flushKSerial();

  const uint32_t timeoutMs = 7000;
  uint32_t start = millis();

  bool got55 = false;

  while (millis() - start < timeoutMs) {
    if (KSerial.available()) {
      int v = KSerial.read();
      if (v < 0) continue;

      Serial.print("ECU byte: 0x");
      if (v < 16) Serial.print('0');
      Serial.println(v, HEX);

      if (v == 0x55) {
        Serial.println("✅ GOT SYNC 0x55 — Test 3 PASSED (ECU is awake)");
        got55 = true;
        break;
      }
    }
    delay(1);
  }

  if (!got55) {
    Serial.println("❌ No 0x55 seen. Common causes:");
    Serial.println("   - K-line not actually connected to OBD pin 7");
    Serial.println("   - Grounds not shared (OBD pin 4/5 to ESP32/Click GND)");
    Serial.println("   - 5-baud timing off (bit-bang accuracy)");
    Serial.println("   - ECU requires more quiet time or ignition key position change");
  }

  // Stop UART so we can re-run init cleanly
  KSerial.end();

  Serial.println("\nWaiting 5 seconds before retry...");
  delay(5000);
}
