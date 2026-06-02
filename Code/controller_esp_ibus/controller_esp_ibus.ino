// ============================================================
// CONTROLLER ESP32
// ============================================================

#include <esp_now.h>
#include <WiFi.h>
#include "esp_wifi.h"

uint8_t droneAddress[] = {0x14, 0x33, 0x5C, 0x54, 0x21, 0xA0};

#define LEFT_X   34
#define LEFT_Y   35
#define RIGHT_X  32
#define RIGHT_Y  33
#define ARM_PIN    26
#define DISARM_PIN 27

#define DEADZONE              200
#define SEND_INTERVAL_MS       20
#define DEBUG_INTERVAL_MS     300
#define BUTTON_DEBOUNCE_MS     50
#define THROTTLE_INCREASE_RATE 250.0f
#define THROTTLE_DECREASE_RATE 600.0f

typedef struct {
  int throttle;
  int yaw;
  int pitch;
  int roll;
  int arm;
} DroneCommand;

DroneCommand command;
esp_now_peer_info_t peerInfo;

int centerLeftX  = 2048;
int centerLeftY  = 2048;
int centerRightX = 2048;
int centerRightY = 2048;

bool armed = false;
float throttleSetpoint = 1000.0f;

bool prevArmBtn    = HIGH;
bool prevDisarmBtn = HIGH;

unsigned long lastArmPress    = 0;
unsigned long lastDisarmPress = 0;
unsigned long lastSend        = 0;
unsigned long lastDebug       = 0;

void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) {
    Serial.println("WARNING: Packet delivery failed.");
  }
}

void calibrate() {
  Serial.println("Calibrating... DO NOT TOUCH JOYSTICKS.");
  delay(1000);

  long sLX = 0, sLY = 0, sRX = 0, sRY = 0;
  for (int i = 0; i < 100; i++) {
    sLX += analogRead(LEFT_X);
    sLY += analogRead(LEFT_Y);
    sRX += analogRead(RIGHT_X);
    sRY += analogRead(RIGHT_Y);
    delay(10);
  }

  centerLeftX  = sLX / 100;
  centerLeftY  = sLY / 100;
  centerRightX = sRX / 100;
  centerRightY = sRY / 100;

  Serial.println("Calibration done.");
  Serial.print("Centers: LX="); Serial.print(centerLeftX);
  Serial.print(" LY="); Serial.print(centerLeftY);
  Serial.print(" RX="); Serial.print(centerRightX);
  Serial.print(" RY="); Serial.println(centerRightY);
}

int mapAxis(int raw, int center, bool reverse) {
  int out;
  if (raw < center - DEADZONE) {
    out = map(raw, 0, center - DEADZONE, 1000, 1500);
  } else if (raw > center + DEADZONE) {
    out = map(raw, center + DEADZONE, 4095, 1500, 2000);
  } else {
    out = 1500;
  }
  out = constrain(out, 1000, 2000);
  if (reverse) out = 3000 - out;
  return out;
}

void updateThrottle(int rawThrottle, float dt) {
  if (!armed) {
    throttleSetpoint = 1000.0f;
    command.throttle = 1000;
    return;
  }

  if (rawThrottle < centerLeftY - DEADZONE) {
    float d = float((centerLeftY - DEADZONE) - rawThrottle) / float(centerLeftY - DEADZONE);
    throttleSetpoint += constrain(d, 0.0f, 1.0f) * THROTTLE_INCREASE_RATE * dt;
  } else if (rawThrottle > centerLeftY + DEADZONE) {
    float d = float(rawThrottle - (centerLeftY + DEADZONE)) / float(4095 - (centerLeftY + DEADZONE));
    throttleSetpoint -= constrain(d, 0.0f, 1.0f) * THROTTLE_DECREASE_RATE * dt;
  }

  throttleSetpoint = constrain(throttleSetpoint, 1000.0f, 2000.0f);
  command.throttle = (int)throttleSetpoint;
}

void updateButtons(int rawThrottle) {
  unsigned long now = millis();

  bool armBtn    = digitalRead(ARM_PIN);
  bool disarmBtn = digitalRead(DISARM_PIN);

  if (prevDisarmBtn == HIGH && disarmBtn == LOW && now - lastDisarmPress > BUTTON_DEBOUNCE_MS) {
    lastDisarmPress = now;
    armed = false;
    throttleSetpoint = 1000.0f;
    command.throttle = 1000;
    command.arm = 1000;
    Serial.println("EMERGENCY DISARM");
  }

  if (prevArmBtn == HIGH && armBtn == LOW && now - lastArmPress > BUTTON_DEBOUNCE_MS) {
    lastArmPress = now;
    if (armed) {
      armed = false;
      throttleSetpoint = 1000.0f;
      command.throttle = 1000;
      command.arm = 1000;
      Serial.println("DISARMED");
    } else {
      bool centered = rawThrottle >= centerLeftY - DEADZONE && rawThrottle <= centerLeftY + DEADZONE;
      if (centered) {
        armed = true;
        throttleSetpoint = 1000.0f;
        command.arm = 2000;
        Serial.println("ARMED");
      } else {
        Serial.println("ARM BLOCKED: center throttle stick first");
      }
    }
  }

  prevArmBtn    = armBtn;
  prevDisarmBtn = disarmBtn;
  command.arm   = armed ? 2000 : 1000;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(ARM_PIN,    INPUT_PULLUP);
  pinMode(DISARM_PIN, INPUT_PULLUP);

  Serial.println("====================================");
  Serial.println("CONTROLLER ESP32 STARTING");
  Serial.println("====================================");

  calibrate();

  WiFi.mode(WIFI_STA);
  delay(100);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  Serial.print("Controller MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW init failed");
    return;
  }

  esp_now_register_send_cb(onSent);

  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, droneAddress, 6);
  peerInfo.channel = 1;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("ERROR: Failed to add peer");
    return;
  }

  command = {1000, 1500, 1500, 1500, 1000};
  lastSend = millis();

  Serial.println("Ready. Sending to drone.");
}

void loop() {
  unsigned long now = millis();

  if (now - lastSend < SEND_INTERVAL_MS) return;

  float dt = (now - lastSend) / 1000.0f;
  if (dt > 0.1f) dt = 0.1f;
  lastSend = now;

  int leftX  = analogRead(LEFT_X);
  int leftY  = analogRead(LEFT_Y);
  int rightX = analogRead(RIGHT_X);
  int rightY = analogRead(RIGHT_Y);

  command.yaw   = mapAxis(leftX,  centerLeftX,  false);
  command.pitch = mapAxis(rightY, centerRightY, false);
  command.roll  = mapAxis(rightX, centerRightX, false);

  updateButtons(leftY);
  updateThrottle(leftY, dt);

  esp_now_send(droneAddress, (uint8_t *)&command, sizeof(command));

  if (now - lastDebug >= DEBUG_INTERVAL_MS) {
    lastDebug = now;
    Serial.print("T:"); Serial.print(command.throttle);
    Serial.print(" Y:"); Serial.print(command.yaw);
    Serial.print(" P:"); Serial.print(command.pitch);
    Serial.print(" R:"); Serial.print(command.roll);
    Serial.print(" ARM:"); Serial.println(command.arm);
  }
}