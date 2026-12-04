#include <Arduino.h>
#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID   "TMPL2KDJbR0tS"
#define BLYNK_TEMPLATE_NAME "capteur1"

#define BLYNK_AUTH_TOKEN "94zprv6ocS9GxNZ2xRXlLBUiflbRTadf"
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

char ssid[] = "Wokwi-GUEST";
char pass[] = "";

const int PIR_PIN = 27;

int lastMotion = -1;
bool sensorEnabled = true;   // état du switch V1 (1 = capteur actif, 0 = désactivé)

// Appelé à la (re)connexion : récupère l'état du switch depuis Blynk
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V1);
  lastMotion = -1;
}

// Appelé quand on bouge le switch V1 dans Blynk
BLYNK_WRITE(V1) {
  sensorEnabled = (param.asInt() == 1);
  lastMotion = -1;   // force un nouvel envoi de l'état de la LED

  if (sensorEnabled) {
    Serial.println("Capteur ACTIVE depuis Blynk");
  } else {
    Serial.println("Capteur DESACTIVE depuis Blynk");
    Blynk.virtualWrite(V0, 0);   // éteint la LED
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);

  Serial.println("Connexion au Wi-Fi Wokwi-GUEST et a Blynk...");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
}

void loop() {
  Blynk.run();

  if (!sensorEnabled || !Blynk.connected()) {
    return;   // capteur désactivé : on ne lit plus le PIR
  }

  int motion = digitalRead(PIR_PIN);

  if (motion != lastMotion) {
    lastMotion = motion;

    int blynkValue = (motion == HIGH) ? 255 : 0;   // 255 = mouvement, 0 = repos
    Blynk.virtualWrite(V0, blynkValue);

    Serial.println(motion == HIGH ? "Mouvement detecte -> V0 = 255" : "Repos -> V0 = 0");
  }
}