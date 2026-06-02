// ============================================
// DRONE ESP32 - FINAL CODE
// Receives ESP-NOW from controller
// Outputs SBUS to Flight Controller via RX6
// ============================================

#include <esp_now.h>
#include <WiFi.h>

// SBUS output pin — connect to FC RX6 pad
#define SBUS_PIN 13

// Failsafe timeout in milliseconds
#define FAILSAFE_TIMEOUT 500

// Data packet structure (must match controller exactly)
typedef struct {
  int throttle;
  int yaw;
  int pitch;
  int roll;
} DroneCommand;

DroneCommand command;
unsigned long lastReceived = 0;
bool failsafe = false;

// SBUS frame buffer
uint8_t sbusFrame[25];

void buildSBUS(int roll, int pitch, int throttle, int yaw) {
  // Map 1000-2000 to SBUS range 172-1811
  int c1 = map(roll,     1000, 2000, 172, 1811);
  int c2 = map(pitch,    1000, 2000, 172, 1811);
  int c3 = map(throttle, 1000, 2000, 172, 1811);
  int c4 = map(yaw,      1000, 2000, 172, 1811);

  memset(sbusFrame, 0, 25);
  sbusFrame[0] = 0x0F; // SBUS header

  // Pack channels into SBUS bit-packed format
  sbusFrame[1]  = (uint8_t)(c1 & 0xFF);
  sbusFrame[2]  = (uint8_t)((c1 >> 8) | (c2 << 3)) & 0xFF;
  sbusFrame[3]  = (uint8_t)((c2 >> 5) | (c3 << 6)) & 0xFF;
  sbusFrame[4]  = (uint8_t)(c3 >> 2) & 0xFF;
  sbusFrame[5]  = (uint8_t)((c3 >> 10) | (c4 << 1)) & 0xFF;
  sbusFrame[6]  = (uint8_t)((c4 >> 7)) & 0xFF;
  sbusFrame[23] = 0x00; // flags
  sbusFrame[24] = 0x00; // SBUS end byte

  Serial1.write(sbusFrame, 25);
}

void onReceive(const esp_now_recv_info *info, const uint8_t *data, int len) {
  memcpy(&command, data, sizeof(command));
  lastReceived = millis();
  failsafe = false;

  Serial.println("Received → T:" + String(command.throttle) +
                 " Y:" + String(command.yaw) +
                 " P:" + String(command.pitch) +
                 " R:" + String(command.roll));
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  WiFi.mode(WIFI_STA);
  delay(500);
  Serial.println("Drone ESP32 MAC: " + WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW init failed");
    return;
  }
  esp_now_register_recv_cb(onReceive);

  // SBUS: 100000 baud, 8E2, inverted
  Serial1.begin(100000, SERIAL_8E2, -1, SBUS_PIN, true);

  // Initialize with safe values
  command.throttle = 1000;
  command.yaw      = 1500;
  command.pitch    = 1500;
  command.roll     = 1500;

  Serial.println("Drone ESP32 ready. Waiting for controller...");
}

void loop() {
  if (millis() - lastReceived > FAILSAFE_TIMEOUT) {
    if (!failsafe) {
      Serial.println("FAILSAFE: No signal. Cutting throttle.");
      failsafe = true;
    }
    command.throttle = 1000;
    command.yaw      = 1500;
    command.pitch    = 1500;
    command.roll     = 1500;
  }

  buildSBUS(
    command.roll,
    command.pitch,
    command.throttle,
    command.yaw
  );

  delay(7); // SBUS sends at ~142Hz
}
