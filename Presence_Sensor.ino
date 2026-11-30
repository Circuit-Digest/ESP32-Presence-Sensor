#include <Arduino.h>

// XIAO ESP32-S3 pins
static const int RADAR_RX_PIN = D7;     // Connects to HLK-LD2420 TX
static const int RADAR_TX_PIN = D6;     // Connects to HLK-LD2420 RX
static const int RELAY_PIN    = D2;     // Connects to Relay IN pin

// Set to false if your relay board is active-LOW
static const bool RELAY_ACTIVE_HIGH = true;

// Radar UART baud rate (115200 is standard on newer HLK-LD2420 firmware; 256000 on older ones)
static const unsigned long RADAR_BAUD = 115200;

// Optional extra hold time in ms after sensor reports OFF (0 = follow sensor Absence Report Delay directly)
static const unsigned long EXTRA_OFF_HOLD_MS = 0;

String lineBuffer = "";
bool presenceDetected = false;
bool relayState = false;
unsigned long lastOffSeenAt = 0;
bool waitingToTurnOff = false;

void setRelay(bool turnOn) {
  relayState = turnOn;
  uint8_t level = turnOn
    ? (RELAY_ACTIVE_HIGH ? HIGH : LOW)
    : (RELAY_ACTIVE_HIGH ? LOW : HIGH);
  digitalWrite(RELAY_PIN, level);
  Serial.printf("[RELAY] Light %s\n", turnOn ? "ON" : "OFF");
}

void handleRadarLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  Serial.printf("[LD2420] %s\n", line.c_str());

  // HLK-LD2420 ASCII output commonly reports "ON", "OFF", and "Range <cm>"
    if (line.equalsIgnoreCase("ON") || line.startsWith("ON")) {
      presenceDetected = true;
      waitingToTurnOff = false;
      if (!relayState) {
        setRelay(true);
      }
    } else if (line.equalsIgnoreCase("OFF") || line.startsWith("OFF")) {
      presenceDetected = false;
      if (EXTRA_OFF_HOLD_MS == 0) {
        if (relayState) {
          setRelay(false);
        }
      } else if (relayState && !waitingToTurnOff) {
      waitingToTurnOff = true;
      lastOffSeenAt = millis();
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  // Initialize relay pin before enabling output
  setRelay(false);
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  // Hardware UART1 on XIAO ESP32-S3 (D7 = RX, D6 = TX)
  Serial1.begin(RADAR_BAUD, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);

  Serial.println("XIAO ESP32-S3 + HLK-LD2420 Relay Controller started.");
}

void loop() {
  while (Serial1.available() > 0) {
    char c = static_cast<char>(Serial1.read());
    if (c == '\n') {
      handleRadarLine(lineBuffer);
      lineBuffer = "";
    } else if (c != '\r') {
      lineBuffer += c;
      if (lineBuffer.length() > 128) {
        lineBuffer = ""; // Prevent runaway buffer on malformed stream
      }
    }
  }

  if (waitingToTurnOff && !presenceDetected) {
    if (millis() - lastOffSeenAt >= EXTRA_OFF_HOLD_MS) {
      waitingToTurnOff = false;
      setRelay(false);
    }
  }
}