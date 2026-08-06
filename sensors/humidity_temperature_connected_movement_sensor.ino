#include "DHT.h"

#define DHTPIN D4       // On reste sur la broche D4
#define DHTTYPE DHT11   // Laisse DHT11 si ton capteur est bleu, mets DHT22 s'il est blanc

DHT dht(DHTPIN, DHTTYPE);
int pirPin = D2;          // Broche du capteur PIR
int ledPin = LED_BUILTIN; // Broche de la LED intégrée au NodeMCU
int pirState = LOW; 

void setup() {
  pinMode(pirPin, INPUT); 
  pinMode(ledPin, OUTPUT); 
  Serial.begin(9600);
  digitalWrite(ledPin, HIGH);
  //delay(1000); 
  Serial.println("\n--- Starting the DHT test ---");
  Serial.println("System ready. Waiting for a movement...");
  dht.begin();
}

void loop() {
  // Le DHT11 est un capteur lent, il lui faut 2 secondes entre chaque mesure
  //delay(2000); 
  int motion = digitalRead(pirPin);
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  if (isnan(h) || isnan(t)) {
    Serial.println(" Error : NodeMCU doesn't receive any signal and the LED is not detecting anything.");
  }
  if (motion == HIGH) {
    digitalWrite(ledPin, LOW);
    if (pirState == LOW) {
      Serial.println("Motion detected! -> LED Shining");
      pirState = HIGH;
      Serial.print("Temperature : ");
      Serial.print(t);
      Serial.print(" °C  |  Humidity : ");
      Serial.print(h);
      Serial.println(" %");
    }
  } else {
    digitalWrite(ledPin, HIGH); // Éteint la LED (HIGH = éteint)
    
    if (pirState == HIGH) {
      Serial.println("Motion ended! -> LED Stopped");
      pirState = LOW;
    }
  }
}
