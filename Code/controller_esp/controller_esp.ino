// ============================================
// DRONE CONTROLLER - FINAL CODE
// Reads joysticks and sends via ESP-NOW
// ============================================

#include <esp_now.h>
#include <WiFi.h>

// --- DRONE ESP32 MAC ADDRESS ---
uint8_t droneAddress[] = {0x14, 0x33, 0x5C, 0x54, 0x21, 0xA0};

// --- LEFT JOYSTICK PINS ---
#define LEFT_X  34   // Yaw (rotate left/right)
#define LEFT_Y  35   // Throttle (up/down)

// --- RIGHT JOYSTICK PINS ---
#define RIGHT_X 32   // Roll (tilt left/right)
#define RIGHT_Y 33   // Pitch (forward/backward)

// --- DEAD ZONE ---
#define DEADZONE 200

// Center values — set during calibration on startup
int centerLeftX  = 2048;
int centerLeftY  = 2048;
int centerRightX = 2048;
int centerRightY = 2048;

// Data packet structure
typedef struct {
  int throttle;  // 1000-2000
  int yaw;       // 1000-2000
  int pitch;     // 1000-2000
  int roll;      // 1000-2000
} DroneCommand;

DroneCommand command;
esp_now_peer_info_t peerInfo;

void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status) {
  if (status != ESP_NOW_SEND_SUCCESS) {
    Serial.println("WARNING: Packet delivery failed");
  }
}

void calibrate() {
  Serial.println("Calibrating... DO NOT TOUCH THE JOYSTICKS");
  delay(1000);

  long sumLX = 0, sumLY = 0, sumRX = 0, sumRY = 0;
  int samples = 100;

  for (int i = 0; i < samples; i++) {
    sumLX += analogRead(LEFT_X);
    sumLY += analogRead(LEFT_Y);
    sumRX += analogRead(RIGHT_X);
    sumRY += analogRead(RIGHT_Y);
    delay(10);
  }

  centerLeftX  = sumLX / samples;
  centerLeftY  = sumLY / samples;
  centerRightX = sumRX / samples;
  centerRightY = sumRY / samples;

  Serial.println("Calibration complete!");
  Serial.println("  Left  X center: " + String(centerLeftX));
  Serial.println("  Left  Y center: " + String(centerLeftY));
  Serial.println("  Right X center: " + String(centerRightX));
  Serial.println("  Right Y center: " + String(centerRightY));
  Serial.println("------------------------------------");
}

void setup() {
  Serial.begin(115200);
  Serial.println("Controller starting...");

  calibrate();

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: ESP-NOW init failed");
    return;
  }
  esp_now_register_send_cb(onSent);

  memcpy(peerInfo.peer_addr, droneAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  Serial.println("ESP-NOW ready. Sending to drone...");
}

void loop() {
  int leftX  = analogRead(LEFT_X);
  int leftY  = analogRead(LEFT_Y);
  int rightX = analogRead(RIGHT_X);
  int rightY = analogRead(RIGHT_Y);

  // Throttle — left Y
  if (leftY < centerLeftY - DEADZONE) {
    command.throttle = map(leftY, centerLeftY - DEADZONE, 0, 1500, 2000);
  } else if (leftY > centerLeftY + DEADZONE) {
    command.throttle = map(leftY, centerLeftY + DEADZONE, 4095, 1500, 1000);
  } else {
    command.throttle = 1500;
  }

  // Yaw — left X
  if (leftX < centerLeftX - DEADZONE) {
    command.yaw = map(leftX, centerLeftX - DEADZONE, 0, 1500, 1000);
  } else if (leftX > centerLeftX + DEADZONE) {
    command.yaw = map(leftX, centerLeftX + DEADZONE, 4095, 1500, 2000);
  } else {
    command.yaw = 1500;
  }

  // Pitch — right Y
  if (rightY < centerRightY - DEADZONE) {
    command.pitch = map(rightY, centerRightY - DEADZONE, 0, 1500, 2000);
  } else if (rightY > centerRightY + DEADZONE) {
    command.pitch = map(rightY, centerRightY + DEADZONE, 4095, 1500, 1000);
  } else {
    command.pitch = 1500;
  }

  // Roll — right X
  if (rightX < centerRightX - DEADZONE) {
    command.roll = map(rightX, centerRightX - DEADZONE, 0, 1500, 1000);
  } else if (rightX > centerRightX + DEADZONE) {
    command.roll = map(rightX, centerRightX + DEADZONE, 4095, 1500, 2000);
  } else {
    command.roll = 1500;
  }

  esp_now_send(droneAddress, (uint8_t *)&command, sizeof(command));

  Serial.println("Sending → T:" + String(command.throttle) +
                 " Y:" + String(command.yaw) +
                 " P:" + String(command.pitch) +
                 " R:" + String(command.roll));

  delay(10);
}