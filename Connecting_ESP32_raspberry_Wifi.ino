/*
 ---------------------------------------------
 Code combiné : Détection de mouvement avec 4 capteurs 
 + Envoi des données en MQTT vers un Raspberry Pi
 Carte : ESP32 Dev Kit
 ---------------------------------------------
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include "DHT.h"

// ==========================================
// CONFIGURATION RESEAU & MQTT
// ==========================================
const char* ssid = "TP-Link_DF15";       // Remplacer par le nom du réseau wifi
const char* password = "36988587";  // Remplacer par le mot de passe wifi
const char* mqtt_server = "192.168.0.103"; // Remplacer par l'adresse IP du Raspberry Pi

WiFiClient espClient;
PubSubClient client(espClient);
unsigned long lastMsg = 0; // Pour gérer le délai entre les envois
const int LED = 2;

// ==========================================
// CONFIGURATION DES CAPTEURS
// ==========================================
// 1. PIR Sensor
const int PIR_SENSOR_OUTPUT_PIN = 13;
int warm_up = 0;

// 2. DHT22 Sensor
#define DHTPIN 4  
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// 3. Ultrasonic Sensor
const int trigPin = 5;
const int echoPin = 18;
#define SOUND_SPEED 0.034
#define CM_TO_INCH 0.393701

// 4. BMP280 Sensor
Adafruit_BMP280 bme;
#define SEALEVELPRESSURE_HPA (1013.25)


// ==========================================
// FONCTIONS DE CONNEXION WIFI ET MQTT
// ==========================================
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connexion a ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  randomSeed(micros());
  Serial.println("\nWiFi connecte");
  Serial.print("Adresse IP: ");
  Serial.println(WiFi.localIP());
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message recu sur le topic [");
  Serial.print(topic);
  Serial.print("] ");
  
  String messageTemp;
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
    messageTemp += (char)payload[i];
  }
  Serial.println();

  // Allumer la LED interne si le message est "1"
  if (messageTemp == "1") {
    digitalWrite(LED, HIGH);
  } else if (messageTemp == "0") {
    digitalWrite(LED, LOW);
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Tentative de connexion MQTT...");
    // ID client aléatoire
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);
    
    if (client.connect(clientId.c_str())) {
      Serial.println("Connecte !");
      client.publish("esp1/status", "ESP32 en ligne et prets pour les capteurs");
      client.subscribe("inTopic"); // Abonnement (pour contrôler la LED par ex)
    } else {
      Serial.print("Echec, code = ");
      Serial.print(client.state());
      Serial.println(" -> Nouvel essai dans 5 secondes");
      delay(5000);
    }
  }
}

// ==========================================
// SETUP
// ==========================================
void setup() {
  pinMode(LED, OUTPUT);
  Serial.begin(9600);

  // Initialisation WiFi & MQTT
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);

  // Initialisation des broches des capteurs
  pinMode(PIR_SENSOR_OUTPUT_PIN, INPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  // Initialisation DHT & BMP280
  dht.begin();
  Wire.begin();
  if (!bme.begin(0x76)) {
    Serial.println("Erreur: BMP280 introuvable, verifiez le cablage !");
    while (1);
  }

  // Attente pour la calibration du capteur PIR (20 sec)
  Serial.println("Attente du calibrage du capteur PIR (20s)...");
  delay(20000); 
  Serial.println("-- Systeme Operationnel --\n");
}

// ==========================================
// BOUCLE PRINCIPALE
// ==========================================
void loop() {
  // Maintien de la connexion MQTT
  if (!client.connected()) {
    reconnect();
  }
  client.loop(); // Indispensable pour gérer les messages entrants/sortants

  int sensor_output = digitalRead(PIR_SENSOR_OUTPUT_PIN);

  if (sensor_output == LOW) {
    // AUCUN MOUVEMENT
    if (warm_up == 1) {
      Serial.println("Fin du mouvement, reinitialisation...");
      warm_up = 0;
      // On évite d'utiliser un grand delay() ici pour ne pas bloquer le client.loop()
    }
  } 
  else {
    // MOUVEMENT DETECTE
    warm_up = 1;
    unsigned long now = millis();
    
    // On publie les données toutes les 2 secondes (2000 ms) tant que le mouvement dure
    if (now - lastMsg > 2000) {
      lastMsg = now;
      
      Serial.println("\n==============================");
      Serial.println("MOUVEMENT DETECTE ! Lecture et envoi MQTT...");

      // Notifier le broker MQTT qu'un mouvement est détecté
      client.publish("esp1/pir/etat", "Mouvement detecte");
      
      // 1. --- LECTURE DHT22 ---
      float h = dht.readHumidity();
      float t = dht.readTemperature();
      if (isnan(h) || isnan(t)) {
        Serial.println("Erreur de lecture du DHT22 !");
      } else {
        Serial.print("- DHT22    -> Humidity: "); Serial.print(h);
        Serial.print("% | Temp: "); Serial.print(t); Serial.println("°C");
        
        // Envoi MQTT
        client.publish("esp1/dht/temperature", String(t).c_str());
        client.publish("esp1/dht/humidite", String(h).c_str());
      }

      // 2. --- LECTURE ULTRASONS ---
      digitalWrite(trigPin, LOW);
      delayMicroseconds(2);
      digitalWrite(trigPin, HIGH);
      delayMicroseconds(10);
      digitalWrite(trigPin, LOW);
      
      long duration = pulseIn(echoPin, HIGH);
      float distanceCm = duration * SOUND_SPEED / 2;
      Serial.print("- Ultrason -> Distance: "); Serial.print(distanceCm); Serial.println(" cm");
      
      // Envoi MQTT
      client.publish("esp1/ultrason/distance", String(distanceCm).c_str());

      // 3. --- LECTURE BMP280 ---
      float bmpTemp = bme.readTemperature();
      float bmpPress = bme.readPressure() / 100.0F;
      float bmpAlt = bme.readAltitude(SEALEVELPRESSURE_HPA);
      
      Serial.print("- BMP280   -> Temp: "); Serial.print(bmpTemp); Serial.print(" °C | ");
      Serial.print("Press: "); Serial.print(bmpPress); Serial.print(" hPa | ");
      Serial.print("Alt: "); Serial.print(bmpAlt); Serial.println(" m");

      // Envoi MQTT
      client.publish("esp1/bmp/temperature", String(bmpTemp).c_str());
      client.publish("esp1/bmp/pression", String(bmpPress).c_str());
      client.publish("esp1/bmp/altitude", String(bmpAlt).c_str());
      
      Serial.println("==============================\n");
    }
  }
}
