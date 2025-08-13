/*************** Blynk Template Details ****************/
#define BLYNK_TEMPLATE_ID "Add your own template id"
#define BLYNK_TEMPLATE_NAME "add your own template name"
#define BLYNK_AUTH_TOKEN "use your own auth token"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <esp_now.h>

/*************** Motor Pins ****************/
#define ENA 9
#define IN1 5
#define IN2 6
#define IN3 7
#define IN4 8
#define ENB 10

/*************** PWM Properties ****************/
const int freq = 5000;
const int resolution = 8; // 0-255
const int ENA_CHANNEL = 0;
const int ENB_CHANNEL = 1;

/*************** Variables ****************/
int x = 50, y = 50;
int targetSpeed = 255;
int currentSpeed = 0;
int accelStep = 2; // Acceleration step
int decelStep = 1; // Deceleration step
unsigned long lastAccelUpdate = 0;
int accelInterval = 10;
bool braking = false;

/*************** Wi-Fi Credentials ****************/
char ssid[] = "your wifi name";
char pass[] = "your wifi password";

/*************** ESP-NOW Settings ****************/
uint8_t followerMAC[] = {0xB8, 0xF8, 0x62, 0xF7, 0xEF, 0x64};
//in the esp now settings part,you should add your follower mac code
typedef struct struct_message {
  int speed;
  int x;
  int y;
  bool brake;
} struct_message;

struct_message leaderData;

/*************** ESP-NOW Send Callback ****************/
void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? " Success" : " Fail");
}

/*************** Setup ****************/
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  // Attach PWM channels
  ledcAttachChannel(ENA, freq, resolution, ENA_CHANNEL);
  ledcAttachChannel(ENB, freq, resolution, ENB_CHANNEL);

  // Connect Blynk
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
  Serial.println("Leader Car Ready");

  // Wi-Fi STA mode for ESP-NOW
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  esp_now_register_send_cb(OnDataSent);

  // Add follower peer
  esp_now_peer_info_t peerInfo;
  memcpy(peerInfo.peer_addr, followerMAC, 6);
  peerInfo.channel = 0; // same channel as Wi-Fi
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println(" Failed to add peer");
  } else {
    Serial.println("Follower added");
  }
}

/*************** Blynk Handlers ****************/
BLYNK_WRITE(V0) { x = param[0].asInt(); } // Joystick X
BLYNK_WRITE(V1) { y = param[0].asInt(); } // Joystick Y
BLYNK_WRITE(V3) {
  braking = param.asInt();
  if (braking) {
    currentSpeed = 0;
    carStop();
    Serial.println(" Instant Brake Activated!");
  }
}

/*************** Main Loop ****************/
void loop() {
  Blynk.run();
  updateSpeed();

  bool moving = (x < 30 || x > 70 || y < 30 || y > 70); // joystick moved

  if (!braking) smartcar();

  // Send data only when car moves
  if (moving) {
    leaderData.speed = currentSpeed;
    leaderData.x = x;
    leaderData.y = y;
    leaderData.brake = braking;

    esp_err_t result = esp_now_send(followerMAC, (uint8_t *)&leaderData, sizeof(leaderData));
    if (result != ESP_OK) {
      Serial.println(" Error sending platooning data");
    } else {
      Serial.println(" Platooning data sent");
    }
  }
}

/*************** Smooth Speed Control ****************/
void updateSpeed() {
  if (millis() - lastAccelUpdate > accelInterval) {
    if (currentSpeed < targetSpeed) {
      currentSpeed += accelStep;
      if (currentSpeed > targetSpeed) currentSpeed = targetSpeed;
    } else if (currentSpeed > targetSpeed) {
      currentSpeed -= decelStep;
      if (currentSpeed < targetSpeed) currentSpeed = targetSpeed;
    }
    if (currentSpeed < 0) currentSpeed = 0;
    if (currentSpeed > 255) currentSpeed = 255;
    lastAccelUpdate = millis();
  }
}

/*************** Smart Car Logic ****************/
void smartcar() {
  bool moving = false;

  if (y > 70 && x > 70) { carForwardRight(); moving = true; }
  else if (y > 70 && x < 30) { carForwardLeft(); moving = true; }
  else if (y < 30 && x > 70) { carBackwardRight(); moving = true; }
  else if (y < 30 && x < 30) { carBackwardLeft(); moving = true; }
  else if (y > 70) { carForward(); moving = true; }
  else if (y < 30) { carBackward(); moving = true; }
  else if (x < 30) { carLeft(); moving = true; }
  else if (x > 70) { carRight(); moving = true; }

  if (!moving) {
    if (currentSpeed > 0) {
      currentSpeed -= decelStep;
      if (currentSpeed < 0) currentSpeed = 0;
      carStopPWM(currentSpeed);
    } else {
      carStop();
    }
  }
}

/*************** Motor Control ****************/
void carForward() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void carBackward() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void carLeft() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void carRight() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void carForwardLeft() {
  ledcWrite(ENA_CHANNEL, currentSpeed / 2);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void carForwardRight() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed / 2);
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
}

void carBackwardLeft() {
  ledcWrite(ENA_CHANNEL, currentSpeed / 2);
  ledcWrite(ENB_CHANNEL, currentSpeed);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void carBackwardRight() {
  ledcWrite(ENA_CHANNEL, currentSpeed);
  ledcWrite(ENB_CHANNEL, currentSpeed / 2);
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
}

void carStop() {
  ledcWrite(ENA_CHANNEL, 0);
  ledcWrite(ENB_CHANNEL, 0);
}

void carStopPWM(int speed) {
  ledcWrite(ENA_CHANNEL, speed);
  ledcWrite(ENB_CHANNEL, speed);
}
