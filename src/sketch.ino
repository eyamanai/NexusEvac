#include <Arduino.h>

/*************************************************************
 * Identifiants Blynk — Dispositif : Zone 1 - Lab A
 *************************************************************/
#define BLYNK_TEMPLATE_ID   "TMPL2JPdiLU3a"
#define BLYNK_TEMPLATE_NAME "NexusEvac"
#define BLYNK_AUTH_TOKEN    "M9EpBbmcTdgT0OlQ-4xAUBjpvJv76tmf"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

/*************************************************************
 * Configuration Wi-Fi & Zone de la carte ESP32
 *************************************************************/
char ssid[] = "Wokwi-GUEST";
char pass[] = "";

const char* ZONE_ESP32 = "Zone 1 - Lab A";

/*************************************************************
 * Broches & paramètres capteur HC-SR04
 *************************************************************/
#define PIN_TRIG 5
#define PIN_ECHO 19
#define SEUIL_CM 50

// Virtual Pins Blynk
#define VPIN_ZONE_AFFECTEE V0  // String  : Zone affectée
#define VPIN_DISTANCE      V1  // Integer : Distance en cm (-1 si hors portée)
#define VPIN_STATUT_ALERTE V2  // String  : Détail de l'état ou de l'anomalie
#define VPIN_BOUTON_CTRL   V3  // Integer : 1 = Surveillance active, 0 = En pause

BlynkTimer timer;
bool surveillanceActive = true;

// Synchronise l'état du bouton V3 dès la connexion à Blynk
BLYNK_CONNECTED() {
  Blynk.syncVirtual(VPIN_BOUTON_CTRL);
}

// Réception de l'état du bouton V3 depuis Blynk
BLYNK_WRITE(VPIN_BOUTON_CTRL) {
  int etatBouton = param.asInt();
  surveillanceActive = (etatBouton == 1);

  if (!surveillanceActive) {
    String msgPause = "EN PAUSE [" + String(ZONE_ESP32) + "] : Controle via bouton Blynk";
    Blynk.virtualWrite(VPIN_ZONE_AFFECTEE, "Aucune (Pause)");
    Blynk.virtualWrite(VPIN_STATUT_ALERTE, msgPause);
    Serial.println(msgPause);
  } else {
    Serial.println("Surveillance reactivee via bouton Blynk.");
  }
}

long lireDistanceCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long duree = pulseIn(PIN_ECHO, HIGH, 30000);
  if (duree == 0) {
    return -1;
  }
  return (long)(duree * 0.034 / 2);
}

void verifierEtEnvoyerBlynk() {
  if (!surveillanceActive) {
    return;
  }

  long distance = lireDistanceCm();

  bool anomalieObstacle = (distance > 0 && distance < SEUIL_CM);
  bool anomalieCapteur  = (distance < 0);
  bool anomalieDetectee = (anomalieObstacle || anomalieCapteur);

  String zoneAffectee;
  String statutAlerte;

  if (anomalieDetectee) {
    zoneAffectee = String(ZONE_ESP32);

    if (anomalieObstacle) {
      statutAlerte = "ANOMALIE [" + String(ZONE_ESP32) + "] : Obstacle a " + String(distance) + " cm (< " + String(SEUIL_CM) + " cm)";
    } else {
      statutAlerte = "ANOMALIE [" + String(ZONE_ESP32) + "] : Hors portee / Erreur lecture capteur";
    }
  } else {
    zoneAffectee = "Aucune (Zone OK : " + String(ZONE_ESP32) + ")";
    statutAlerte = "OK - Passage libre (" + String(ZONE_ESP32) + ")";
  }

  Blynk.virtualWrite(VPIN_ZONE_AFFECTEE, zoneAffectee);
  Blynk.virtualWrite(VPIN_DISTANCE, distance);
  Blynk.virtualWrite(VPIN_STATUT_ALERTE, statutAlerte);

  Serial.print("Zone ESP32: ");
  Serial.print(ZONE_ESP32);
  Serial.print(" | Dist: ");
  Serial.print(distance);
  Serial.print(" cm | V0: ");
  Serial.print(zoneAffectee);
  Serial.print(" | V2: ");
  Serial.println(statutAlerte);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  Serial.print("Demarrage ESP32 - ");
  Serial.println(ZONE_ESP32);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  timer.setInterval(1500L, verifierEtEnvoyerBlynk);
}

void loop() {
  Blynk.run();
  timer.run();
}