
#define BLYNK_TEMPLATE_ID "TMPL2FQg3_bsi"
#define BLYNK_TEMPLATE_NAME "New Template"
#define BLYNK_AUTH_TOKEN "kUasAJLdhxZUpRq-0skRWpGBlzaGVzLa"

// Ligne hedhi mouhema barcha bech tchouf les messages fel Serial Monitor
#define BLYNK_PRINT Serial 

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>

// Réseau Wi-Fi virtuel mte3 Wokwi (MA TBADDELHACH)
char ssid[] = "Wokwi-GUEST";
char pass[] = "";

const int smokePin = 34;  
const int coPin = 35;     

int smokeThreshold = 2200; 
int coThreshold = 2800; 

// Hadi bech t7akem fi l'alarme mel Blynk (Switch V1)
bool alarmEnabled = true; 

BlynkTimer timer;

// Fonction tet3ayet automatiquement ki tbadal el Switch fel Blynk
BLYNK_WRITE(V1) {
  alarmEnabled = param.asInt(); 
  Serial.print("Alarme active ? : ");
  Serial.println(alarmEnabled ? "OUI" : "NON");
}

// Fonction bech taba3th el données lel Gauge (V0)
void envoyerBlynk() {
  int valSmoke = analogRead(smokePin);
  Blynk.virtualWrite(V0, valSmoke); 
}

void setup() {
  Serial.begin(115200);
  
  // 1. Connexion lel Wi-Fi (Wokwi)
  Serial.print("Connexion au WiFi...");
  WiFi.begin(ssid, pass);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connecte !");

  // 2. Connexion lel Blynk
  Blynk.config(BLYNK_AUTH_TOKEN);
  if (Blynk.connect()) {
    Serial.println("Blynk Connecte !");
  } else {
    Serial.println("Mochkla fel connexion Blynk. T'akked mel Token !");
  }
  
  // Naba3thou el données kol seconde
  timer.setInterval(1000L, envoyerBlynk);
  
  Serial.println("Systeme d'alerte demarre...");
}

void loop() {
  Blynk.run();  
  timer.run();

  int smokeValue = analogRead(smokePin);
  int coValue = analogRead(coPin);

  Serial.print("Smoke: ");
  Serial.print(smokeValue);
  Serial.print(" | CO: ");
  Serial.println(coValue);

  // Logique mte3 l'alarme
  if (alarmEnabled) {
    if (smokeValue > smokeThreshold) {
      Serial.println(">>> ALERTE ! FUMEE DETECTEE (MQ2) <<<");
    } 
    else if (coValue > coThreshold) {
      Serial.println(">>> ALERTE ! MONOXYDE DE CARBONE DETECTE (MQ7) <<<");
    } 
  }
  
  delay(1000);
}