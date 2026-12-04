// 1. Identifiants Blynk (Template NexusEvac & Device Zone 1 - Lab A)
#define BLYNK_TEMPLATE_ID "TMPL2DNDgPMpE"
#define BLYNK_TEMPLATE_NAME "NexusEvac"
#define BLYNK_AUTH_TOKEN "Gs9ioWfvdmfoi7nZqVHQhzr6pmWWKc6u"

#define BLYNK_PRINT Serial

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// Réseau Wi-Fi simulé dans Wokwi
char ssid[] = "Wokwi-GUEST";
char pass[] = "";

// Broches du capteur de flamme (Zone 1 - Lab A)
#define FLAME_AO_PIN 34
#define FLAME_DO_PIN 18

// Ajuste ce seuil selon la valeur AO observée au repos vs en présence de flamme
int seuilAO = 1500;

// État du bouton "Contrôler capteur" (V3) : 1 = capteur actif, 0 = capteur désactivé
bool capteurActif = true;

BlynkTimer timer;

// Réception de l'état du bouton "Contrôler capteur" sur V3
BLYNK_WRITE(V3) {
  int etatBouton = param.asInt();
  capteurActif = (etatBouton == 1);

  Serial.print("Bouton V3 (Controler capteur) : ");
  Serial.println(capteurActif ? "ACTIF (1)" : "DESACTIVE (0)");

  if (!capteurActif) {
    Blynk.virtualWrite(V1, 0);
  }
}

// Synchronisation de l'état de V3 à la connexion Blynk
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V3);
}

void envoyerVersBlynk() {
  int valAO = analogRead(FLAME_AO_PIN);
  int valDO = digitalRead(FLAME_DO_PIN);
  int etatDO = (valDO == LOW) ? 1 : 0;

  int etatAlerte = 0;
  bool flammeDetectee = false;

  if (capteurActif) {
    flammeDetectee = (valAO < seuilAO) || (valDO == LOW);
    etatAlerte = flammeDetectee ? 1 : 0;
  }

  Serial.print("Zone 1 - Lab A | Actif: ");
  Serial.print(capteurActif ? "OUI" : "NON");
  Serial.print(" | AO: ");
  Serial.print(valAO);
  Serial.print(" | DO: ");
  Serial.print(valDO == LOW ? "LOW" : "HIGH");
  Serial.print(" | Etat: ");
  if (!capteurActif) {
    Serial.println("CAPTEUR DESACTIVE");
  } else {
    Serial.println(flammeDetectee ? "FLAMME DETECTEE" : "NORMAL");
  }

  // Envoi des valeurs vers les Virtual Pins Blynk
  Blynk.virtualWrite(V0, valAO);      // Flame Analog Level (AO)
  Blynk.virtualWrite(V1, etatAlerte); // Zone 1 Lab A Fire Alert (1 = alerte, 0 = normal)
  Blynk.virtualWrite(V2, etatDO);     // Flame Digital Trigger (DO) (1 = LOW, 0 = HIGH)
}

void setup() {
  Serial.begin(115200);
  pinMode(FLAME_AO_PIN, INPUT);
  pinMode(FLAME_DO_PIN, INPUT);

  Serial.println("Test capteur flamme (Zone 1 - Lab A) pret.");
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // Envoi périodique toutes les 1000 ms (1 seconde)
  timer.setInterval(1000L, envoyerVersBlynk);
}

void loop() {
  Blynk.run();
  timer.run();
}