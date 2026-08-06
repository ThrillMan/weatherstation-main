const int PIR_SENSOR_OUTPUT_PIN = 13;  /* PIR sensor O/P pin */
int warm_up;

#include "DHT.h"
#define DHTPIN 4  
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// --- AJOUTS POUR LE CAPTEUR À ULTRASONS ---
const int trigPin = 5;
const int echoPin = 18;
#define SOUND_SPEED 0.034
#define CM_TO_INCH 0.393701
// ------------------------------------------

long duration;
float distanceCm;
float distanceInch;

#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>   // Bibliothèque pour le BMP280

Adafruit_BMP280 bme;           // Objet pour le BMP280
#define SEALEVELPRESSURE_HPA (1013.25)

void setup() {
  pinMode(PIR_SENSOR_OUTPUT_PIN, INPUT);
  Serial.begin(9600); /* Define baud rate for serial communication */
  Serial.println("Waiting For Power On Warm Up");
  Serial.println(F("DHTxx test!"));
  
  // Attente pour que le PIR se calibre (20 secondes)
  delay(20000); 
  Serial.println("Ready!");
  
  dht.begin();
  
  pinMode(trigPin, OUTPUT); // Sets the trigPin as an Output
  pinMode(echoPin, INPUT); // Sets the echoPin as an Input
  
  Serial.println(F("BMP280 test"));
  Wire.begin();
  
  bool status;
  // Initialisation du BMP280 à l'adresse 0x76
  status = bme.begin(0x76);  
  if (!status) {
    Serial.println("Could not find a valid BMP280 sensor, check wiring!");
    while (1);
  }

  Serial.println("-- System Online --\n");
}

void loop() {
  // --- LECTURE PIR EN PREMIER ---
  int sensor_output = digitalRead(PIR_SENSOR_OUTPUT_PIN);
  
  if( sensor_output == LOW ) {
    // Si PAS de mouvement :
    if( warm_up == 1 ) {
      Serial.print("Warming Up\n");
      warm_up = 0;
      delay(2000);
    }
    // On ne fait rien d'autre. 
    // J'ai enlevé le message "No object in sight" pour ne pas polluer l'écran.
    delay(500); // Petite pause pour ne pas surcharger le processeur
  }
  else {
    // Si un MOUVEMENT EST DÉTECTÉ :
    Serial.println("\n==============================");
    Serial.println("MOUVEMENT DETECTE ! Lecture des capteurs :");   
    warm_up = 1;
    
    // 1. --- LECTURE DHT22 ---
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    float f = dht.readTemperature(true);

    if (isnan(h) || isnan(t) || isnan(f)) {
      Serial.println(F("Failed to read from DHT sensor!"));
    } else {
      float hif = dht.computeHeatIndex(f, h);
      float hic = dht.computeHeatIndex(t, h, false);
      Serial.print(F("- DHT22    -> Humidity: ")); Serial.print(h);
      Serial.print(F("% | Temp: ")); Serial.print(t); Serial.println(F("°C"));
    }

    // 2. --- LECTURE ULTRASONS ---
    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);
    
    duration = pulseIn(echoPin, HIGH);
    distanceCm = duration * SOUND_SPEED/2;
    distanceInch = distanceCm * CM_TO_INCH;
    
    Serial.print("- Ultrason -> Distance: ");
    Serial.print(distanceCm);
    Serial.println(" cm");
    
    // 3. --- LECTURE BMP280 ---
    Serial.println("- BMP280   -> ");
    printValues();
    
    Serial.println("==============================\n");
    
    // Pause de 2 secondes pour ne pas répéter la lecture trop vite 
    // tant que la personne est devant le capteur PIR
    delay(2000); 
  } 
}

void printValues() {
  Serial.print("              Temperature = ");
  Serial.print(bme.readTemperature());
  Serial.println(" *C");
  
  Serial.print("              Pressure = ");
  Serial.print(bme.readPressure() / 100.0F);
  Serial.println(" hPa");

  Serial.print("              Approx. Altitude = ");
  Serial.print(bme.readAltitude(SEALEVELPRESSURE_HPA));
  Serial.println(" m");
}