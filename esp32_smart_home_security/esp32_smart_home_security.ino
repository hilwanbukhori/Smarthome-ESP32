/*
  Smart Home Security & Automation — ESP32
  ------------------------------------------------
  Sensor  : DHT11 (suhu & kelembapan), LDR (cahaya), PIR (gerakan)
  Aktuator: LED indikator, LCD 16x2 I2C, Buzzer aktif, Relay 1ch, Servo SG90

  CATATAN LIBRARY (WAJIB, kalau tidak diganti kode ini TIDAK akan compile di ESP32):
   - Servo.h bawaan Arduino TIDAK kompatibel dengan ESP32.
     Install & gunakan library "ESP32Servo" (Sketch > Include Library > Manage Libraries).
   - LiquidCrystal_I2C dipakai tanpa method printf() karena banyak versi library
     tidak menyediakannya. Format manual pakai snprintf() + lcd.print().

  CARA UPLOAD WEB DASHBOARD (folder data/):
   1. Pastikan struktur folder sketch seperti ini:
        esp32_smart_home_security/
          esp32_smart_home_security.ino
          data/
            index.html
            style.css
            script.js
   2. Install ekstensi "arduino-littlefs-upload" (earlephilhower) di Arduino IDE 2.x:
      unduh .vsix dari https://github.com/earlephilhower/arduino-littlefs-upload/releases,
      taruh di folder plugins (~/.arduinoIDE/plugins/ atau %USERPROFILE%\.arduinoIDE\plugins\),
      lalu restart IDE.
   3. Buka project ini (bukan sketch kosong!), lalu Ctrl+Shift+P > "Upload LittleFS to
      Pico/ESP8266/ESP32", SEBELUM atau SESUDAH upload sketch.
   4. Setelah ESP32 connect WiFi, buka http://<IP-ESP32>/ atau http://smarthome.local/
      Dashboard di folder data/ yang akan tampil — bukan HTML tertanam di kode lagi.

  
*/

#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>

// ---------- Pin mapping (sudah diverifikasi cocok dengan wiring) ----------
#define DHTPIN 4
#define DHTTYPE DHT11
#define LDRPIN 34
#define PIRPIN 14
#define LEDPIN 2
#define LDRLEDPIN 26
#define RELAYPIN 15
#define BUZZERPIN 27
#define SERVOPIN 13

// ---------- WiFi ----------
const char* ssid = "hilwan";
const char* password = "123456788";
const char* mdnsHost = "smarthome"; // akses via http://smarthome.local/

DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo doorServo;
WebServer server(80);

// ---------- State ----------
bool lampOn = false;
bool autoLamp = true;
bool alarmActive = false;
bool doorLocked = true;
bool motionDetected = false;
bool armed = true;           // mode keamanan aktif/nonaktif dari dashboard
int  lightThreshold = 1500;  // ambang gelap untuk auto lamp, diatur via slider
float temperature = 0.0;
float humidity = 0.0;
int lightLevel = 0;
unsigned long lastSensorUpdate = 0;
unsigned long lastMotionCheck = 0;
unsigned long lastHistoryUpdate = 0;

// ---------- Riwayat data untuk grafik (buffer melingkar) ----------
#define HISTORY_LEN 30
float tempHistory[HISTORY_LEN];
int   lightHistory[HISTORY_LEN];
int historyIndex = 0;
int historyCount = 0;

void pushHistory() {
  tempHistory[historyIndex] = temperature;
  lightHistory[historyIndex] = lightLevel;
  historyIndex = (historyIndex + 1) % HISTORY_LEN;
  if (historyCount < HISTORY_LEN) historyCount++;
}

// ---------- Helpers ----------
void sendJson(const String& json) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void handleStatus() {
  String json = "{";
  json += "\"temperature\":" + String(temperature, 1) + ",";
  json += "\"humidity\":" + String(humidity, 0) + ",";
  json += "\"lightLevel\":" + String(lightLevel) + ",";
  json += "\"motionDetected\":" + String(motionDetected ? "true" : "false") + ",";
  json += "\"lampOn\":" + String(lampOn ? "true" : "false") + ",";
  json += "\"autoLamp\":" + String(autoLamp ? "true" : "false") + ",";
  json += "\"locked\":" + String(doorLocked ? "true" : "false") + ",";
  json += "\"alarm\":" + String(alarmActive ? "true" : "false") + ",";
  json += "\"armed\":" + String(armed ? "true" : "false") + ",";
  json += "\"threshold\":" + String(lightThreshold) + ",";
  json += "\"ssid\":\"" + String(ssid) + "\"";
  json += "}";
  sendJson(json);
}

void handleHistory() {
  int start = (historyCount < HISTORY_LEN) ? 0 : historyIndex;
  String json = "{\"temp\":[";
  for (int i = 0; i < historyCount; i++) {
    int idx = (start + i) % HISTORY_LEN;
    json += String(tempHistory[idx], 1);
    if (i < historyCount - 1) json += ",";
  }
  json += "],\"light\":[";
  for (int i = 0; i < historyCount; i++) {
    int idx = (start + i) % HISTORY_LEN;
    json += String(lightHistory[idx]);
    if (i < historyCount - 1) json += ",";
  }
  json += "]}";
  sendJson(json);
}

void handleRoot() {
  File file = LittleFS.open("/index.html", "r");
  if (!file) {
    server.send(404, "text/plain", "index.html tidak ditemukan di LittleFS. Sudah upload folder data/?");
    return;
  }
  server.streamFile(file, "text/html");
  file.close();
}

void handleControl() {
  if (!server.hasArg("action")) {
    server.send(400, "text/plain", "Action required");
    return;
  }

  String action = server.arg("action");
  if (action == "toggleLamp") {
    lampOn = !lampOn;
    digitalWrite(RELAYPIN, lampOn ? HIGH : LOW);
    digitalWrite(LDRLEDPIN, lampOn ? HIGH : LOW);
  } else if (action == "toggleAutoLamp") {
    autoLamp = !autoLamp;
  } else if (action == "setThreshold") {
    if (server.hasArg("value")) {
      lightThreshold = constrain(server.arg("value").toInt(), 0, 4095);
    }
  } else if (action == "lockDoor") {
    doorLocked = true;
    doorServo.write(60);
  } else if (action == "unlockDoor") {
    doorLocked = false;
    doorServo.write(135);
  } else if (action == "toggleArmed") {
    armed = !armed;
    if (!armed) {
      alarmActive = false;
      digitalWrite(LEDPIN, LOW);
      digitalWrite(BUZZERPIN, LOW);
    }
  } else if (action == "resetAlarm") {
    alarmActive = false;
    digitalWrite(LEDPIN, LOW);
    digitalWrite(BUZZERPIN, LOW);
  }

  handleStatus();
}

void updateLcd() {
  char line1[17];
  char line2[17];
  snprintf(line1, sizeof(line1), "T:%.1fC H:%.0f%%", temperature, humidity);
  snprintf(line2, sizeof(line2), "L:%d %s", lightLevel, armed ? "ARM" : "OFF");

  lcd.setCursor(0, 0);
  lcd.print("                "); // bersihkan baris (hindari sisa karakter lama)
  lcd.setCursor(0, 0);
  lcd.print(line1);
  lcd.setCursor(0, 1);
  lcd.print("                ");
  lcd.setCursor(0, 1);
  lcd.print(line2);
}

void checkMotion() {
  motionDetected = digitalRead(PIRPIN) == HIGH;

  if (armed && motionDetected) {
    alarmActive = true;
    digitalWrite(LEDPIN, millis() % 500 < 250 ? HIGH : LOW);
    digitalWrite(BUZZERPIN, HIGH);
  } else if (!alarmActive) {
    digitalWrite(LEDPIN, LOW);
    digitalWrite(BUZZERPIN, LOW);
  }
}

void readSensors() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) temperature = t;
  if (!isnan(h)) humidity = h;

  lightLevel = analogRead(LDRPIN);

  if (autoLamp) {
    lampOn = lightLevel < lightThreshold;
    digitalWrite(RELAYPIN, lampOn ? HIGH : LOW);
  }
  digitalWrite(LDRLEDPIN, lampOn ? HIGH : LOW);

  updateLcd();
}

void setup() {
  Serial.begin(115200);
  pinMode(LDRPIN, INPUT);
  pinMode(PIRPIN, INPUT);
  pinMode(LEDPIN, OUTPUT);
  pinMode(LDRLEDPIN, OUTPUT);
  pinMode(RELAYPIN, OUTPUT);
  pinMode(BUZZERPIN, OUTPUT);
  digitalWrite(LEDPIN, LOW);
  digitalWrite(LDRLEDPIN, LOW);
  digitalWrite(RELAYPIN, LOW);
  digitalWrite(BUZZERPIN, LOW);

  dht.begin();
  lcd.init();
  lcd.backlight();
  lcd.print("Booting...");

  doorServo.setPeriodHertz(50);
  doorServo.attach(SERVOPIN, 500, 2400);
  doorServo.write(60);

  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount gagal! Pastikan folder data/ sudah di-upload.");
  }

  WiFi.begin(ssid, password);
  Serial.print("Menghubungkan WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Terhubung. IP: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin(mdnsHost)) {
    Serial.print("Akses juga bisa lewat: http://");
    Serial.print(mdnsHost);
    Serial.println(".local/");
  }

  // Serve dashboard statis dari LittleFS (data/index.html, style.css, script.js)
  server.on("/", HTTP_GET, handleRoot);
  server.serveStatic("/style.css", LittleFS, "/style.css");
  server.serveStatic("/script.js", LittleFS, "/script.js");

  server.on("/api/status", handleStatus);
  server.on("/api/history", handleHistory);
  server.on("/api/control", handleControl);
  server.onNotFound([]() {
    server.send(404, "text/plain", "Not found");
  });

  server.begin();
}

void loop() {
  server.handleClient();

  unsigned long now = millis();
  if (now - lastMotionCheck > 100) {
    lastMotionCheck = now;
    checkMotion();
  }
  if (now - lastSensorUpdate > 3000) {
    lastSensorUpdate = now;
    readSensors();
  }
  if (now - lastHistoryUpdate > 15000) {
    lastHistoryUpdate = now;
    pushHistory();
  }
}