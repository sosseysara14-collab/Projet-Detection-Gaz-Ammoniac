#include <DHT.h>
#include <Servo.h>
#include <LiquidCrystal_I2C.h>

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
#define SEUIL_WARNING 300  // Début d'alerte gaz (ADC)
#define SEUIL_DANGER  600  // Danger critique gaz (ADC)

#define TEMP_WARNING   40.0 // Alerte température (°C)
#define TEMP_CRITICAL  50.0 // Température critique (°C)

// --- INITIALISATION DES COMPOSANTS ---
DHT dht(DHT_PIN, DHT_TYPE);
Servo mechaServo;
LiquidCrystal_I2C lcd(0x27, 16, 2); // Adresse I2C 0x27 pour LCD 16x2

unsigned long previousMillisBuzzer = 0;
bool buzzerState = LOW;

// Memory states
int lastGasValue = -999;
float lastTemp = -999.0;
float lastHum = -999.0;
String lastStateStr = "";

// VERROU DE SÉCURITÉ (LATCH)
bool dangerLatched = false; 

void setup() {
  Serial.begin(9600);

  // Configuration des broches
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BTN_RESET, INPUT_PULLUP);

  // Initialisation de l'écran LCD
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Systeme Gaz IoT");
  lcd.setCursor(0, 1);
  lcd.print("Initialisation..");

  // États initiaux des actionneurs
  digitalWrite(LED_GREEN, HIGH);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(RELAY_PIN, LOW);
  noTone(BUZZER_PIN);

  // Servo-moteur (Vanne fermée)
  mechaServo.attach(SERVO_PIN);
  mechaServo.write(0);

  dht.begin();
  delay(1500);
  lcd.clear();
}

void loop() {
  unsigned long currentMillis = millis();

  // 1. Lecture des capteurs et du bouton RESET
  int gasValue = analogRead(MQ2_PIN);
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  bool resetPressed = (digitalRead(BTN_RESET) == LOW); // Appui sur le bouton RESET

  bool dhtValid = !isnan(temp) && !isnan(hum);
  if (!dhtValid) {
    temp = 25.0;
    hum = 50.0;
  }

  // 2. Activation du Verrou (Latch) si le seuil DANGER est atteint
  if (gasValue >= SEUIL_DANGER || (dhtValid && temp >= TEMP_CRITICAL)) {
    dangerLatched = true; // L'alarme reste verrouillée !
  }

  // 3. Déverrouillage si le bouton RESET est appuyé
  if (resetPressed) {
    if (gasValue < SEUIL_DANGER && temp < TEMP_CRITICAL) {
      dangerLatched = false;
      Serial.println("\n[ACTION] Bouton RESET appuye : Alarme de-verrouillee !\n");
    } else {
      Serial.println("\n[ATTENTION] RESET impossible : Gaz ou Temp encore trop eleves !\n");
    }
    delay(300); // Anti-rebond
  }

  String currentStateStr = "";
  String relayStatus = "";
  String valveStatus = "";

  // 4. Traitement des états de sécurité
  if (dangerLatched) {
    // --- ÉTAT DANGER (MAINTENU JUSQU'AU RESET) ---
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, HIGH);

    mechaServo.write(90);           // Vanne OUVERTE
    digitalWrite(RELAY_PIN, HIGH);  // Ventilation ON
    tone(BUZZER_PIN, 1000);         // Buzzer Continu

    currentStateStr = "DANGER";
    relayStatus = "Ventilation ACTIVEE (ON)";
    valveStatus = "Vanne d'urgence OUVERTE";

    // Affichage LCD DANGER
    lcd.setCursor(0, 0);
    lcd.print("! DANGER GAZ !  ");
    lcd.setCursor(0, 1);
    lcd.print("G:");
    lcd.print(gasValue);
    lcd.print(" RESET requis");
  }
  else if (gasValue >= SEUIL_WARNING || (dhtValid && temp >= TEMP_WARNING)) {
    // --- ÉTAT WARNING ---
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(LED_YELLOW, HIGH);
    digitalWrite(LED_RED, LOW);

    mechaServo.write(0);
    digitalWrite(RELAY_PIN, LOW);

    // Buzzer Intermittent
    if (currentMillis - previousMillisBuzzer >= 250) {
      previousMillisBuzzer = currentMillis;
      buzzerState = !buzzerState;
      if (buzzerState) tone(BUZZER_PIN, 800);
      else noTone(BUZZER_PIN);
    }

    currentStateStr = "WARNING";
    relayStatus = "Ventilation DESACTIVEE (OFF)";
    valveStatus = "Vanne FERMEE";

    // Affichage LCD WARNING
    lcd.setCursor(0, 0);
    lcd.print("ATTENTION GAZ  ");
    lcd.setCursor(0, 1);
    lcd.print("G:");
    lcd.print(gasValue);
    lcd.print(" T:");
    lcd.print((int)temp);
    lcd.print("C  ");
  }
  else {
    // --- ÉTAT NORMAL ---
    digitalWrite(LED_GREEN, HIGH);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_RED, LOW);

    mechaServo.write(0);
    digitalWrite(RELAY_PIN, LOW);
    noTone(BUZZER_PIN);

    currentStateStr = "NORMAL";
    relayStatus = "Ventilation DESACTIVEE (OFF)";
    valveStatus = "Vanne FERMEE";

    // Affichage LCD NORMAL
    lcd.setCursor(0, 0);
    lcd.print("Etat: NORMAL    ");
    lcd.setCursor(0, 1);
    lcd.print("G:");
    lcd.print(gasValue);
    lcd.print(" T:");
    lcd.print((int)temp);
    lcd.print("C  ");
  }

  // 5. Envoi des données Série vers Streamlit / Moniteur Série
  bool gasChanged = abs(gasValue - lastGasValue) >= 5;
  bool tempChanged = abs(temp - lastTemp) >= 0.5;
  bool stateChanged = (currentStateStr != lastStateStr);

  if (gasChanged || tempChanged || stateChanged || resetPressed) {
    lastGasValue = gasValue;
    lastTemp = temp;
    lastHum = hum;
    lastStateStr = currentStateStr;

    Serial.println("------------------------------------------");
    Serial.print("Valeur Gaz (ADC) : "); Serial.println(gasValue);
    Serial.print("Temperature      : "); Serial.print(temp, 1); Serial.println(" C");
    Serial.print("Humidite         : "); Serial.print(hum, 1); Serial.println(" %");
    Serial.print("Etat Systeme     : "); Serial.println(currentStateStr);
    Serial.print("Relais           : "); Serial.println(relayStatus);
    Serial.print("Servo            : "); Serial.println(valveStatus);
    Serial.println("------------------------------------------\n");
  }

  delay(100);
}
