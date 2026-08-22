#include <DHT.h>
#include <Servo.h>

// --- DEFINITION DES BROCHES (PINS) ---
#define MQ2_PIN A0
#define DHT_PIN 7
#define DHT_TYPE DHT22

#define LED_GREEN  2
#define LED_YELLOW 3
#define LED_RED    4
#define BUZZER_PIN 5
#define SERVO_PIN  6
#define RELAY_PIN  8
#define BTN_RESET  9

// --- SEUILS DE DÉTECTION ---
#define SEUIL_WARNING 300  // Début d'alerte gaz
#define SEUIL_DANGER  600  // Danger critique gaz

#define TEMP_WARNING   40.0 // Alerte température (°C)
#define TEMP_CRITICAL  50.0 // Température critique (°C)
#define HUM_MIN        20.0 // Seuil humidité basse (%)
#define HUM_MAX        85.0 // Seuil humidité haute (%)

// --- OBJETS ---
DHT dht(DHT_PIN, DHT_TYPE);
Servo mechaServo;

// --- VARIABLES DE TIMING ET ÉTATS ---
unsigned long previousMillisBuzzer = 0;
bool buzzerState = LOW;

// Mémoire des anciennes valeurs pour éviter de saturer le Moniteur Série
int lastGasValue = -999;
float lastTemp = -999.0;
float lastHum = -999.0;
String lastStateStr = "";

bool alarmMuted = false;

void setup() {
  Serial.begin(9600);

  // Configuration des E/S
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BTN_RESET, INPUT_PULLUP);

  // Initialisation sécurisée des actionneurs
  digitalWrite(LED_GREEN, HIGH);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(RELAY_PIN, LOW);
  noTone(BUZZER_PIN);

  // Positionnement initial du Servomoteur (Vanne fermée)
  mechaServo.attach(SERVO_PIN);
  mechaServo.write(0);

  // Initialisation du capteur DHT22
  dht.begin();

  Serial.println("==========================================");
  Serial.println("   SYSTEME DE DETECTION DE FUITE DE GAZ   ");
  Serial.println("         INITIALISATION EN COURS...       ");
  Serial.println("==========================================");

  // Pause de préchauffage/stabilisation du capteur réel
  delay(2000);

  Serial.println("=== SYSTEME PRET ET EN SURVEILLANCE ===\n");
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. Lecture des capteurs et du bouton RESET
  int gasValue = analogRead(MQ2_PIN);
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  bool resetPressed = (digitalRead(BTN_RESET) == LOW); // Appui sur le bouton (PULLUP)

  // Prise en compte du bouton de réinitialisation/Silence
  if (resetPressed) {
    alarmMuted = true;
    noTone(BUZZER_PIN);
    Serial.println("\n[ACTION] Bouton RESET appuye : Buzzer en sourdine !\n");
    delay(300); // Anti-rebond
  }

  // Si la concentration redescend sous le seuil d'alerte, réactiver le son pour la prochaine fois
  if (gasValue < SEUIL_WARNING && temp < TEMP_WARNING) {
    alarmMuted = false;
  }

  // Vérification de la validité de la lecture du DHT22
  bool dhtValid = !isnan(temp) && !isnan(hum);
  if (!dhtValid) {
    temp = 25.0; // Valeur par défaut si le capteur n'est pas prêt
    hum = 50.0;
  }

  String currentStateStr = "";
  String relayStatus = "";
  String valveStatus = "";

  // 2. Évaluation des états de sécurité
  if (gasValue >= SEUIL_DANGER || (dhtValid && temp >= TEMP_CRITICAL)) {
    // --- ÉTAT DANGER ---
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, HIGH);

    mechaServo.write(90);           // Servo OUVERT (90°)
    digitalWrite(RELAY_PIN, HIGH);  // Relais ON (Ventilation activée)

    if (!alarmMuted) {
      tone(BUZZER_PIN, 1000);       // Buzzer Son Continu (1000 Hz)
    } else {
      noTone(BUZZER_PIN);
    }

    currentStateStr = "DANGER";
    relayStatus = "Ventilation ACTIVEE (ON)";
    valveStatus = "Vanne d'urgence OUVERTE";
  }
  else if (gasValue >= SEUIL_WARNING || (dhtValid && temp >= TEMP_WARNING)) {
    // --- ÉTAT WARNING ---
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, HIGH);
    digitalWrite(LED_RED, LOW);

    mechaServo.write(0);           // Servo FERMÉ (0°)
    digitalWrite(RELAY_PIN, LOW);  // Relais OFF

    if (!alarmMuted) {
      // Buzzer Intermittent
      if (currentMillis - previousMillisBuzzer >= 250) {
        previousMillisBuzzer = currentMillis;
        buzzerState = !buzzerState;
        if (buzzerState) {
          tone(BUZZER_PIN, 800);   // Bip 800 Hz
        } else {
          noTone(BUZZER_PIN);
        }
      }
    } else {
      noTone(BUZZER_PIN);
    }

    currentStateStr = "WARNING";
    relayStatus = "Ventilation DESACTIVEE (OFF)";
    valveStatus = "Vanne FERMEE";
  }
  else {
    // --- ÉTAT NORMAL ---
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, LOW);

    mechaServo.write(0);           // Servo FERMÉ (0°)
    digitalWrite(RELAY_PIN, LOW);  // Relais OFF
    noTone(BUZZER_PIN);            // Buzzer OFF

    currentStateStr = "NORMAL";
    relayStatus = "Ventilation DESACTIVEE (OFF)";
    valveStatus = "Vanne FERMEE";
  }

  // 3. Affichage sur le Moniteur Série (UNIQUEMENT en cas de variation des paramètres)
  bool gasChanged = abs(gasValue - lastGasValue) >= 5;
  bool tempChanged = abs(temp - lastTemp) >= 0.5;
  bool humChanged = abs(hum - lastHum) >= 0.5;
  bool stateChanged = (currentStateStr != lastStateStr);

  if (gasChanged || tempChanged || humChanged || stateChanged || resetPressed) {

    lastGasValue = gasValue;
    lastTemp = temp;
    lastHum = hum;
    lastStateStr = currentStateStr;

    // Écriture dans le Moniteur Série
    Serial.println("------------------------------------------");
    Serial.print("Valeur Gaz (ADC) : "); Serial.println(gasValue);
    Serial.print("Temperature      : "); Serial.print(temp, 1); Serial.println(" C");
    Serial.print("Humidite         : "); Serial.print(hum, 1); Serial.println(" %");
    Serial.print("Etat Systeme     : "); Serial.println(currentStateStr);
    Serial.print("Relais           : "); Serial.println(relayStatus);
    Serial.print("Servo            : "); Serial.println(valveStatus);
    Serial.print("Bouton RESET     : "); Serial.println(resetPressed ? "APPUYE (MUTE)" : "REPOS");

    // Diagnostics supplémentaires du matériel
    if (!dhtValid) {
      Serial.println("Diag. Capteur    : ATTENTE / ERREUR DE LECTURE DHT22");
    } else if (temp >= TEMP_CRITICAL) {
      Serial.println("Diag. Capteur    : SURCHAUFFE CRITIQUE DETECTEE !");
    } else if (hum > HUM_MAX || hum < HUM_MIN) {
      Serial.println("Diag. Capteur    : HUMIDITE EXTREME (VERIFIER DANS LE MANUEL)");
    }
    Serial.println("------------------------------------------\n");
  }
}
