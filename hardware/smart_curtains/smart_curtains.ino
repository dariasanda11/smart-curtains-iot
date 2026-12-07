// Smart Curtains - ESP32 firmware
// Syncs with Firebase Realtime Database: manual open/close from the web dashboard,
// time-based schedules (NTP, Romania time zone) and an adaptive mode driven by a light sensor (LDR).
//
// WiFi and Firebase credentials live in secrets.h (copy secrets.example.h -> secrets.h).

#include <Arduino.h>
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <time.h>

#include "secrets.h"  // WIFI_SSID, WIFI_PASSWORD, API_KEY, DATABASE_URL

// --- Pins ---
const int m1PinA = 17;   // motor 1 (H-bridge input A)
const int m1PinB = 16;   // motor 1 (H-bridge input B)
const int m2PinA = 19;   // motor 2 (H-bridge input A)
const int m2PinB = 18;   // motor 2 (H-bridge input B)

const int ldrPin = 34;   // light sensor (analog)

const int TIME_TO_MOVE_MS = 700;  // how long the motors run for a full open/close

FirebaseData fbdo;
FirebaseData fbdoSend;
FirebaseAuth auth;
FirebaseConfig config;

bool signupOK = false;
String currentStatus = "";

bool adaptiveMode = false;
int luxThreshold = 50;
int currentLightPercent = 0;

unsigned long lastTimeCheck = 0;
unsigned long lastSensorCheck = 0;

const char* ntpServer = "pool.ntp.org";
const char* time_zone = "EET-2EEST,M3.5.0/3,M10.5.0/4";  // Romania, with daylight saving

// --- Motors ---
void stopMotors() {
  digitalWrite(m1PinA, LOW); digitalWrite(m1PinB, LOW);
  digitalWrite(m2PinA, LOW); digitalWrite(m2PinB, LOW);
  Serial.println(">> Motoare: STOP");
}

void openCurtains() {
  Serial.println(">> Execut: DESCHIDERE");
  digitalWrite(m1PinA, HIGH); digitalWrite(m1PinB, LOW);
  digitalWrite(m2PinA, HIGH); digitalWrite(m2PinB, LOW);
  delay(TIME_TO_MOVE_MS);
  stopMotors();
}

void closeCurtains() {
  Serial.println(">> Execut: INCHIDERE");
  digitalWrite(m1PinA, LOW); digitalWrite(m1PinB, HIGH);
  digitalWrite(m2PinA, LOW); digitalWrite(m2PinB, HIGH);
  delay(TIME_TO_MOVE_MS);
  stopMotors();
}

// --- Light sensor + adaptive mode ---
void handleLightSensor() {
  if (!signupOK) return;

  int analogVal = analogRead(ldrPin);
  int currentLight = map(analogVal, 0, 4095, 0, 100);
  currentLight = constrain(currentLight, 0, 100);

  // Only push to the database when the value really changes
  if (abs(currentLight - currentLightPercent) > 1) {
    currentLightPercent = currentLight;
    Firebase.RTDB.setInt(&fbdoSend, "/sensor/currentLight", currentLightPercent);
  }

  if (Firebase.RTDB.getBool(&fbdo, "/adaptiveMode")) {
    adaptiveMode = fbdo.boolData();
  }
  if (Firebase.RTDB.getInt(&fbdo, "/luxThreshold")) {
    luxThreshold = fbdo.intData();
  }

  if (adaptiveMode) {
    // Small dead band around the threshold so the curtains don't flap back and forth
    int pragDeschidere = luxThreshold + 1;
    int pragInchidere = luxThreshold - 1;

    if (currentLight >= pragDeschidere) {
      if (currentStatus != "OPEN") {
        Serial.printf(" [AUTO] Lumina (%d) >= Prag (%d). DESCHID.\n", currentLight, pragDeschidere);
        openCurtains();
        currentStatus = "OPEN";
        Firebase.RTDB.setString(&fbdoSend, "/curtainStatus", "OPEN");
      }
    } else if (currentLight <= pragInchidere) {
      if (currentStatus != "CLOSED") {
        Serial.printf(" [AUTO] Lumina (%d) <= Prag (%d). INCHID.\n", currentLight, pragInchidere);
        closeCurtains();
        currentStatus = "CLOSED";
        Firebase.RTDB.setString(&fbdoSend, "/curtainStatus", "CLOSED");
      }
    } else {
      Serial.printf("[NEUTRU] Senzor: %d%% vs Slider: %d%%\n", currentLight, luxThreshold);
    }
  }
}

// --- Schedules ---
String getCurrentTime() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) return "";
  char timeStringBuff[6];
  strftime(timeStringBuff, sizeof(timeStringBuff), "%H:%M", &timeinfo);
  return String(timeStringBuff);
}

void checkSchedules() {
  String nowTime = getCurrentTime();
  if (nowTime == "") return;

  if (Firebase.RTDB.getJSON(&fbdo, "/rules")) {
    FirebaseJson *json = fbdo.jsonObjectPtr();
    size_t len = json->iteratorBegin();
    String key, value = "";
    int type = 0;

    for (size_t i = 0; i < len; i++) {
      json->iteratorGet(i, type, key, value);
      FirebaseJson ruleJson;
      FirebaseJsonData resultTime, resultAction;
      ruleJson.setJsonData(value);
      ruleJson.get(resultTime, "time");
      ruleJson.get(resultAction, "action");

      if (resultTime.success && resultAction.success) {
        if (resultTime.to<String>() == nowTime) {
          String action = resultAction.to<String>();

          if (action == "Open" && currentStatus != "OPEN") {
            Serial.println("[TIMER] Execut: OPEN");
            openCurtains();
            currentStatus = "OPEN";
            Firebase.RTDB.setString(&fbdoSend, "/curtainStatus", "OPEN");
          } else if (action == "Close" && currentStatus != "CLOSED") {
            Serial.println("[TIMER] Execut: CLOSE");
            closeCurtains();
            currentStatus = "CLOSED";
            Firebase.RTDB.setString(&fbdoSend, "/curtainStatus", "CLOSED");
          }
        }
      }
    }
    json->iteratorEnd();
  }
}

// --- Setup / loop ---
void setup() {
  Serial.begin(115200);

  pinMode(m1PinA, OUTPUT); pinMode(m1PinB, OUTPUT);
  pinMode(m2PinA, OUTPUT); pinMode(m2PinB, OUTPUT);
  pinMode(ldrPin, INPUT);
  stopMotors();

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectare WiFi...");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println(" OK!");

  configTzTime(time_zone, ntpServer);
  struct tm timeinfo;
  int retry = 0;
  while (!getLocalTime(&timeinfo) && retry < 10) {
    Serial.print("."); delay(500); retry++;
  }
  if (getLocalTime(&timeinfo)) Serial.println("\nOra sincronizata!");

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  if (Firebase.signUp(&config, &auth, "", "")) { signupOK = true; }  // anonymous sign-in
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

void loop() {
  if (Firebase.ready() && signupOK) {
    unsigned long currentMillis = millis();

    // Manual command from the web dashboard
    if (Firebase.RTDB.getString(&fbdo, "/curtainStatus")) {
      String newStatus = fbdo.stringData();
      if (newStatus != currentStatus && currentStatus != "") {
        if (newStatus == "OPEN") openCurtains();
        else if (newStatus == "CLOSED") closeCurtains();
        currentStatus = newStatus;
      } else if (currentStatus == "") {
        currentStatus = newStatus;  // first read after boot: sync state without moving
      }
    }

    if (currentMillis - lastSensorCheck > 2000) {   // light sensor every 2 s
      lastSensorCheck = currentMillis;
      handleLightSensor();
    }

    if (currentMillis - lastTimeCheck > 30000) {    // schedules every 30 s
      lastTimeCheck = currentMillis;
      checkSchedules();
    }
  }
  delay(500);
}
