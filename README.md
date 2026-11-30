# Presence-Based Workbench Lighting with HLK-LD2420, XIAO ESP32-S3, and Relay

An automated workbench lamp controller built around the **HLK-LD2420** 24 GHz millimeter-wave (mmWave) radar sensor, a **Seeed Studio XIAO ESP32-S3**, and a **relay module**. Unlike traditional motion sensors that turn off while you sit still, the HLK-LD2420 detects subtle micro-movements—including chest and muscle motion from breathing—and can sense through non-metallic surfaces such as wood, plastic, and thin/non-metallic partitions.

---

## Key Features & Radar Mechanics

* **24 GHz mmWave Micro-Motion Sensing:** Detects presence and subtle breathing movements across configurable **0.70 m range gates**.
* **Trigger vs. Hold Thresholds:**
  * **Trigger Threshold:** Controls initial detection when entering a gate.
  * **Hold Threshold:** Keeps the `ON` state active while you remain present with minimal movement.
* **Absence Report Delay:** Sets how many seconds the radar remains in the `ON` state after presence drops or you leave before switching to `OFF` (default is typically `30s`; lower values like `5s` clear `OFF` faster during testing or quick exits).
* **`OFF` State Definition:** `OFF` means no presence is currently detected within your configured gates and thresholds—the radar module itself stays powered and actively scanning rather than entering a sleep state.
* **Configuration Tool:** Use the official HLK-LD2420 PC configuration utility (via a USB-to-TTL adapter) to visualize gate energy, tune thresholds, and adjust absence delay.

---

## Safety Warning

> **Mains AC & Electrical Safety:** Switching AC mains lighting (110 V / 230 V) carries serious risks of electric shock, fire, or hardware damage. Disconnect all AC mains power before wiring relay terminals, keep low-voltage 3.3 V / 5 V signal wires physically separated from mains wiring, house mains connections inside an insulated enclosure, and verify relay polarity (`active-HIGH` vs. `active-LOW`) before connecting a live lamp.

---

## Hardware & Wiring (3.3 V Logic)

Both the HLK-LD2420 and Seeed Studio XIAO ESP32-S3 operate on **3.3 V** logic. Always share a **common ground (`GND`)** across the radar, XIAO ESP32-S3, and relay module, and keep metal objects or enclosures away from the front etched patch antenna.

| HLK-LD2420 Pin | XIAO ESP32-S3 Pin | Relay Module Pin | Notes |
| :--- | :--- | :--- | :--- |
| **3V3** | **3V3** | — | Supply 3.3 V only (do not feed 5 V into `3V3`) |
| **TX** | **D7 (GPIO44 / RX)** | — | Crossed UART: radar `TX` to ESP32 `RX` |
| **RX** | **D6 (GPIO43 / TX)** | — | Crossed UART: radar `RX` to ESP32 `TX` |
| **GND** | **GND** | **GND** | Common ground across all modules |
| — | **5V** (or rated coil supply) | **VCC** | Check your relay module's rated coil voltage |
| — | **D2 (GPIO3)** | **IN** | Relay control signal pin |

---

## Setup & Usage

1. **Tune the Radar First:** Connect the HLK-LD2420 to a USB-to-TTL adapter (`3.3 V` logic) and use the configuration software to set your active distance gates, **Trigger Threshold**, **Hold Threshold**, and **Absence Report Delay**.
2. **Test Low-Voltage Wiring:** Wire the HLK-LD2420, XIAO ESP32-S3, and relay module with a common `GND` and **no AC mains connected**.
3. **Verify Relay Polarity:** Confirm whether your relay module energizes on `HIGH` or `LOW` (`RELAY_ACTIVE_HIGH` in the code).
4. **Flash the Sketch:** Upload the Arduino code below to the XIAO ESP32-S3 and open the **Serial Monitor** at `115200` baud to verify `[LD2420]` and `[RELAY]` messages.
5. **Connect the Lamp Load Safely:** With mains power completely disconnected, wire the switched live conductor through the relay's `COM` and `NO` (Normally Open) terminals inside a safe enclosure.

---

## Arduino Code (`XIAO ESP32-S3`)

```cpp
#include <Arduino.h>

// XIAO ESP32-S3 pins
static const int RADAR_RX_PIN = D7;     // Connects to HLK-LD2420 TX
static const int RADAR_TX_PIN = D6;     // Connects to HLK-LD2420 RX
static const int RELAY_PIN    = D2;     // Connects to Relay IN pin

// Set to false if your relay board is active-LOW
static const bool RELAY_ACTIVE_HIGH = true;

// Radar UART baud rate (115200 standard on newer firmware; 256000 on older firmware)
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

  setRelay(false);
  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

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
        lineBuffer = "";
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
