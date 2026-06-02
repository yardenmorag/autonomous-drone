// ============================================================
// DRONE ESP32
// ============================================================

#include <esp_now.h>
#include <WiFi.h>
#include "esp_wifi.h"

#define IBUS_TX_PIN 13

#define FAILSAFE_TIMEOUT_MS  5000
#define IBUS_INTERVAL_MS        7
#define DEBUG_INTERVAL_MS     300

typedef struct {
  int throttle;
  int yaw;
  int pitch;
  int roll;
  int arm;
} DroneCommand;

DroneCommand command = {1000, 1500, 1500, 1500, 1000};

unsigned long lastPacket = 0;
unsigned long lastDebug  = 0;
bool failsafe = true;

void onReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(DroneCommand)) {
    Serial.print("WARNING: Wrong packet size: ");
    Serial.println(len);
    return;
  }

  memcpy(&command, data, sizeof(command));

  command.throttle = constrain(command.throttle, 1000, 2000);
  command.yaw      = constrain(command.yaw,      1000, 2000);
  command.pitch    = constrain(command.pitch,    1000, 2000);
  command.roll     = constrain(command.roll,     1000, 2000);
  command.arm      = constrain(command.arm,      1000, 2000);

  lastPacket = millis();
  failsafe   = false;
}

void sendIBus(int roll, int pitch, int throttle, int yaw, int arm) {
  uint16_t ch[14];

  ch[0] = constrain(roll,     1000, 2000);
  ch[1] = constrain(pitch,    1000, 2000);
  ch[2] = constrain(throttle, 1000, 2000);
  ch[3] = constrain(yaw,      1000, 2000);
  ch[4] = constrain(arm,      1000, 2000);
  for (int i = 5; i < 14; i++) ch[i] = 1500;

  uint8_t packet[32];
  packet[0] = 0x20;
  packet[1] = 0x40;

  for (int i = 0; i < 14; i++) {
    packet[2 + i * 2] = ch[i] & 0xFF;
    packet[3 + i * 2] = (ch[i] >> 8) & 0xFF;
  }

  uint16_t checksum = 0xFFFF;
  for (int i = 0; i < 30; i++) checksum -= packet[i];
  packet[30] = checksum & 0xFF;
  packet[31] = (checksum >> 8) & 0xFF;

  Serial1.write(packet, 32);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial1.begin(115200, SERIAL_8N1, -1, IBUS_TX_PIN);

  WiFi.mode(WIFI_STA);
  delay(500);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  Serial.println("====================================");
  Serial.println("DRONE ESP32 STARTING");
  Serial.println("====================================");
  Serial.print("Drone MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW init failed");
    return;
  }

  esp_now_register_recv_cb(onReceive);

  lastPacket = millis();

  Serial.println("Ready. Waiting for controller...");
}

void loop() {
  unsigned long now = millis();

  if (now - lastPacket > FAILSAFE_TIMEOUT_MS) {
    if (!failsafe) {
      Serial.println("FAILSAFE: signal lost.");
      failsafe = true;
    }
    command.throttle = 1000;
    command.yaw      = 1500;
    command.pitch    = 1500;
    command.roll     = 1500;
    command.arm      = 1000;
  }

  sendIBus(
    command.roll,
    command.pitch,
    command.throttle,
    command.yaw,
    command.arm
  );

  if (now - lastDebug >= DEBUG_INTERVAL_MS) {
    lastDebug = now;
    if (failsafe) {
      Serial.println("FAILSAFE active.");
    } else {
      Serial.print("T:"); Serial.print(command.throttle);
      Serial.print(" Y:"); Serial.print(command.yaw);
      Serial.print(" P:"); Serial.print(command.pitch);
      Serial.print(" R:"); Serial.print(command.roll);
      Serial.print(" ARM:"); Serial.println(command.arm);
    }
  }

  delay(IBUS_INTERVAL_MS);
}