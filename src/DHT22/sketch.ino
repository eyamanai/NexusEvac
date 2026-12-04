// Must be defined at the very top before including Blynk headers
#define BLYNK_TEMPLATE_ID   "TMPL2pYT7X8KQ"
#define BLYNK_TEMPLATE_NAME "NexusEvac"
#define BLYNK_AUTH_TOKEN    "kBdkRg10zcK6U7dnjJbY5EXpMeZVGkrl"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LiquidCrystal_I2C.h>
#include "DHT.h"

// --- Per-Node Zone Identity ---
const char* NODE_ID   = "ESP32-ZONE-01";
const char* ZONE_NAME = "Floor 1 - Lab A";
const char* LCD_ID    = "ZONE-01";      // Short id for the 16-character LCD

// --- Wi-Fi Credentials ---
const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";
const int   WIFI_CHANNEL  = 6;   // Faster connection in Wokwi (use 0 on real hardware)

// --- Hardware Pins ---
#define DHTPIN 4
#define DHTTYPE DHT22

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define SCREEN_ADDRESS 0x3C

#define LCD_ADDRESS 0x27
#define LCD_COLS 16
#define LCD_ROWS 2

#define BUZZER_PIN 25
#define PASSIVE_BUZZER true     // Wokwi buzzer only makes sound with tone()
#define BUZZER_FREQ 2000

// --- Thresholds & Timing ---
const float TEMP_THRESHOLD = 30.0;
const float HUM_THRESHOLD  = 75.0;

const unsigned long READ_INTERVAL_MS    = 2000;
const unsigned long BLYNK_PUSH_MS       = 5000;   // Send telemetry every 5s
const unsigned long ALERT_EVENT_MS      = 30000;  // Re-trigger Blynk event every 30s in alert
const unsigned long WIFI_RETRY_MS       = 15000;  // Re-issue WiFi.begin only every 15s
const unsigned long BLYNK_RETRY_MS      = 5000;   // Retry Blynk.connect every 5s when Wi-Fi is up
const unsigned long BUZZER_PULSE_MS     = 300;    // Buzzer on-time per pulse
const unsigned long BUZZER_CYCLE_MS     = 1000;   // Repeat buzzer pulse every 1s during alert

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLS, LCD_ROWS);
DHT dht(DHTPIN, DHTTYPE);

unsigned long lastReadMs        = 0;
unsigned long lastBlynkPushMs   = 0;
unsigned long lastAlertEventMs  = 0;
unsigned long lastWifiRetryMs   = 0;
unsigned long lastBlynkRetryMs  = 0;
unsigned long lastBuzzerCycleMs = 0;
unsigned long buzzerOnSinceMs   = 0;

bool buzzerIsOn      = false;
bool wasInAlert      = false;
bool wifiAnnounced   = false;
bool currentAnyAlert = false;

// --- Sensor on/off, controlled from Blynk (Switch widget on V3) ---
bool sensorEnabled = true;
bool stateDirty    = true;   // Forces an immediate refresh when the state changes

// ---------------------------------------------------------------------
// Blynk handlers
// ---------------------------------------------------------------------
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V3);   // Get the current switch position from the cloud
}

BLYNK_WRITE(V3) {
  bool newState = (param.asInt() == 1);
  if (newState != sensorEnabled) {
    sensorEnabled = newState;
    stateDirty = true;
    Serial.print("Sensor control from Blynk: ");
    Serial.println(sensorEnabled ? "ON" : "OFF");
  }
}

// ---------------------------------------------------------------------
// Buzzer
// ---------------------------------------------------------------------
void setBuzzer(bool active) {
  if (PASSIVE_BUZZER) {
    if (active) tone(BUZZER_PIN, BUZZER_FREQ);
    else noTone(BUZZER_PIN);
  } else {
    digitalWrite(BUZZER_PIN, active ? HIGH : LOW);
  }
  buzzerIsOn = active;
  if (active) {
    buzzerOnSinceMs = millis();
  }
}

void serviceBuzzer(bool anyAlert, unsigned long now) {
  if (!anyAlert) {
    if (buzzerIsOn) {
      setBuzzer(false);
    }
    return;
  }

  if (!buzzerIsOn && (now - lastBuzzerCycleMs >= BUZZER_CYCLE_MS || lastBuzzerCycleMs == 0)) {
    lastBuzzerCycleMs = now;
    setBuzzer(true);
  } else if (buzzerIsOn && (now - buzzerOnSinceMs >= BUZZER_PULSE_MS)) {
    setBuzzer(false);
  }
}

// ---------------------------------------------------------------------
// Connectivity
// ---------------------------------------------------------------------
void serviceConnectivity(unsigned long now) {
  if (WiFi.status() != WL_CONNECTED) {
    wifiAnnounced = false;
    if (now - lastWifiRetryMs >= WIFI_RETRY_MS) {
      lastWifiRetryMs = now;
      Serial.print("Connecting to Wi-Fi SSID: ");
      Serial.println(WIFI_SSID);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD, WIFI_CHANNEL);
    }
    return;
  }

  if (!wifiAnnounced) {
    wifiAnnounced = true;
    Serial.print("Wi-Fi connected! IP: ");
    Serial.println(WiFi.localIP());
  }

  if (!Blynk.connected()) {
    if (now - lastBlynkRetryMs >= BLYNK_RETRY_MS) {
      lastBlynkRetryMs = now;
      Serial.println("Connecting to Blynk...");
      if (Blynk.connect(5000)) {
        Serial.println("Connected to Blynk!");
      } else {
        Serial.println("Blynk connect attempt timed out.");
      }
    }
  }
}

// ---------------------------------------------------------------------
// Blynk telemetry
// ---------------------------------------------------------------------
void pushToBlynk(float temperature, float humidity, bool tempAlert, bool humAlert, bool forceEvent) {
  bool anyAlert = tempAlert || humAlert;

  String reason = "OK";
  if (tempAlert && humAlert) reason = "ALERT: TEMP & HUM";
  else if (tempAlert) reason = "ALERT: HIGH TEMP";
  else if (humAlert) reason = "ALERT: HIGH HUM";

  // Full message for the serial console
  String statusMsg = String(NODE_ID) + " | " + String(ZONE_NAME) + " -> " + reason;

  Serial.print("Telemetry -> T=");
  Serial.print(temperature, 1);
  Serial.print("C, H=");
  Serial.print(humidity, 1);
  Serial.print("%, Status=");
  Serial.println(statusMsg);

  if (!Blynk.connected()) {
    Serial.println("Blynk not connected; skipping virtualWrite/logEvent.");
    return;
  }

  Blynk.virtualWrite(V0, temperature);
  Blynk.virtualWrite(V1, humidity);
  Blynk.virtualWrite(V2, String(ZONE_NAME) + ": " + reason);   // Short text for the dashboard widget

  if (anyAlert && forceEvent) {
    String eventMsg = "Zone: " + String(ZONE_NAME) + " (" + String(NODE_ID) + ") | " +
                      reason + " | T=" + String(temperature, 1) + "C, H=" + String(humidity, 1) + "%";
    Serial.print("Logging Blynk event zone_alert: ");
    Serial.println(eventMsg);
    Blynk.logEvent("zone_alert", eventMsg);
  }
}

void pushSensorOffToBlynk() {
  Serial.println("Sensor OFF -> monitoring paused.");
  if (Blynk.connected()) {
    Blynk.virtualWrite(V2, String(ZONE_NAME) + ": SENSOR OFF");
  }
}

// ---------------------------------------------------------------------
// Screens (OLED + LCD show the same information)
// ---------------------------------------------------------------------
void lcdPrintLine(uint8_t row, const char* text) {
  char buf[LCD_COLS + 1];
  snprintf(buf, sizeof(buf), "%-16s", text);   // Pad with spaces to overwrite old characters
  lcd.setCursor(0, row);
  lcd.print(buf);
}

void updateDisplays(float temperature, float humidity, bool tempAlert, bool humAlert) {
  bool anyAlert = tempAlert || humAlert;

  // ----- OLED -----
  display.clearDisplay();
  display.setTextSize(1);

  if (anyAlert) {
    display.fillRect(0, 0, SCREEN_WIDTH, 10, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(2, 1);
    display.print("ALERT: ");
    display.print(NODE_ID);
  } else {
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 1);
    display.print("OK: ");
    display.print(NODE_ID);
  }

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 18);
  display.print(temperature, 1);
  display.print(" C");
  display.setCursor(0, 42);
  display.print(humidity, 1);
  display.print(" %");
  display.display();

  // ----- LCD 16x2 -----
  char line1[LCD_COLS + 1];
  char line2[LCD_COLS + 1];
  snprintf(line1, sizeof(line1), "%s %s", anyAlert ? "ALERT" : "OK", LCD_ID);
  snprintf(line2, sizeof(line2), "%.1fC %.1f%%", temperature, humidity);
  lcdPrintLine(0, line1);
  lcdPrintLine(1, line2);
}

void showSensorOff() {
  // OLED
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 1);
  display.print("OFF: ");
  display.print(NODE_ID);
  display.setTextSize(2);
  display.setCursor(0, 24);
  display.print("SENSOR OFF");
  display.display();

  // LCD
  char line1[LCD_COLS + 1];
  snprintf(line1, sizeof(line1), "OFF %s", LCD_ID);
  lcdPrintLine(0, line1);
  lcdPrintLine(1, "SENSOR OFF");
}

void showSensorError() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(ZONE_NAME);
  display.println("Sensor error");
  display.display();

  lcdPrintLine(0, LCD_ID);
  lcdPrintLine(1, "Sensor error");
}

// ---------------------------------------------------------------------
// Setup & loop
// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(BUZZER_PIN, OUTPUT);
  setBuzzer(false);

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println("OLED init failed.");
    while (true);
  }

  lcd.init();
  lcd.backlight();
  lcdPrintLine(0, LCD_ID);
  lcdPrintLine(1, "Starting node...");

  dht.begin();

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(ZONE_NAME);
  display.println("Starting node...");
  display.display();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, WIFI_CHANNEL);
  lastWifiRetryMs = millis();

  Blynk.config(BLYNK_AUTH_TOKEN, "blynk.cloud", 80);
  lastBlynkRetryMs = millis();
}

void loop() {
  unsigned long now = millis();

  serviceConnectivity(now);
  if (WiFi.status() == WL_CONNECTED && Blynk.connected()) {
    Blynk.run();
  }

  serviceBuzzer(currentAnyAlert, now);

  bool due = (now - lastReadMs >= READ_INTERVAL_MS);
  if (!due && !stateDirty) {
    return;
  }
  lastReadMs = now;

  // ----- Sensor switched OFF from Blynk -----
  if (!sensorEnabled) {
    if (stateDirty) {
      stateDirty = false;
      currentAnyAlert = false;
      wasInAlert = false;
      setBuzzer(false);
      showSensorOff();
      pushSensorOffToBlynk();
    }
    return;
  }

  // ----- Sensor ON -----
  bool justEnabled = stateDirty;
  stateDirty = false;

  float humidity    = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("DHT22 read failed.");
    showSensorError();
    return;
  }

  bool tempAlert = temperature > TEMP_THRESHOLD;
  bool humAlert  = humidity > HUM_THRESHOLD;
  bool anyAlert  = tempAlert || humAlert;
  currentAnyAlert = anyAlert;

  updateDisplays(temperature, humidity, tempAlert, humAlert);

  // Reset buzzer cycle when a new alert starts so it sounds immediately
  if (anyAlert && !wasInAlert) {
    lastBuzzerCycleMs = 0;
  }

  // Push telemetry every BLYNK_PUSH_MS, when the alert state changes, or right after re-enabling
  bool stateChanged = (anyAlert != wasInAlert);
  if (stateChanged || justEnabled || now - lastBlynkPushMs >= BLYNK_PUSH_MS) {
    lastBlynkPushMs = now;

    // Log an event on alert start, then re-trigger every ALERT_EVENT_MS
    bool forceEvent = false;
    if (anyAlert && (!wasInAlert || now - lastAlertEventMs >= ALERT_EVENT_MS)) {
      forceEvent = true;
      lastAlertEventMs = now;
    }

    pushToBlynk(temperature, humidity, tempAlert, humAlert, forceEvent);
  }

  wasInAlert = anyAlert;
}