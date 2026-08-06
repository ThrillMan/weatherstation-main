#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h> //For the HTTPS
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include "DHT.h"
#include <Preferences.h>

Preferences preferences;      

unsigned long lastMsg = 0; 
const int LED = 2;

//PIR Sensor Configuration
const int PIR_SENSOR_OUTPUT_PIN = 13;
int warm_up = 0;

//DHT22 Sensor Configuration
#define DHTPIN 4  
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

//Ultrasonic Sensor Configuration
const int trigPin = 5;
const int echoPin = 18;
#define SOUND_SPEED 0.034

//BMP280 Sensor Configuration
Adafruit_BMP280 bme;
#define SEALEVELPRESSURE_HPA (1013.25)

//Connection to the website Configuration
String serverName = ""; 
String apiKey = "";
const char* ssid = "TP-Link_DF15"; 
WiFiClientSecure secureClient;

//Chronometer
unsigned long lastDataTime = 0; 
const unsigned long DATA_INTERVAL = 30000; // 2 minutes 
unsigned long lastAlertTime = 0;
const unsigned long ALERT_COOLDOWN = 10000; // Break to not spam the Raspberry

void setup() {
  pinMode(LED, OUTPUT);
  Serial.begin(9600); //Universal baud rate, working for every components

  //Getting WiFi Connexion parameters
  preferences.begin("wifi_data", true); //Opening the chest
  String wifiPass = preferences.getString("password", ""); //Getting password. If it cannot found the password, we get an empty text
  preferences.end(); //Closing the chest

  if (wifiPass == "") { //It didn't recover the password
    Serial.println("ERROR : Wi-Fi password was not found in the NVS !");
    return; //We stop here
  }

  //Getting API and server name Parameters
  preferences.begin("Server_data", true);
  apiKey = preferences.getString("apikey", ""); 
  serverName = preferences.getString("server_name", "");
  preferences.end();

  if (apiKey == "") {
    Serial.println("ERROR : API key was not found in the NVS !");
    return;
  }
  if (serverName == "") {
    Serial.println("ERROR : Server name was not found in the NVS !");
    return;
  }

  Serial.println();
  //Connecting to the WiFi
  Serial.print("Conneting to the following Wi-Fi : ");
  Serial.println(ssid);
  WiFi.begin(ssid, wifiPass.c_str());
  //Waiting while we are not connected to the wifi
  while (WiFi.status() != WL_CONNECTED) { 
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi connected !");
  Serial.print("IP Adress : ");
  Serial.println(WiFi.localIP());

  //Initialising sensors pins
  pinMode(PIR_SENSOR_OUTPUT_PIN, INPUT);
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  
  //DHT and BMP280 initialisation
  dht.begin();
  Wire.begin();
  if (!bme.begin(0x76)) {
    Serial.println("BMP280 not found. Verify the cables");
    while (1);
  }

  //Waiting the PIR calibration
  Serial.println("Waiting for the PIR calibration ... ");
  delay(20000); 
  secureClient.setInsecure(); // TODO: has to be changed later as well
  Serial.println("System is working\n");
}

void loop() {
  //Sending data every Data_interval secondes
  unsigned long now = millis();
  if (now - lastDataTime >= DATA_INTERVAL) {
    lastDataTime = now;
    
    Serial.println("\n Captors reading ...");
    float h = dht.readHumidity();
    float t = bme.readTemperature();
    float p = bme.readPressure() / 100.0F; 

    // Sanity Checks
    if (isnan(h) || isnan(t) || isnan(p)) {
      Serial.println("Error while reading one of the sensors. Sending aborted.");
    } 
    else if (t < -20.0 || t > 60.0 || h < 0.0 || h > 100.0 || p < 850.0 || p > 1100.0) {
      Serial.println("Do not send it to the website since it may be incorrect of someone could sabotage our data");
    } 
    else {
      Serial.printf("- Temp: %.2f C | Hum: %.2f %% | Press: %.2f hPa\n", t, h, p);
      
      if(WiFi.status() == WL_CONNECTED){
        HTTPClient http;
        http.begin(secureClient, serverName); 
        http.addHeader("x-api-key", apiKey.c_str());
        http.addHeader("Content-Type", "application/json");
        
        //Payload with datas
        String jsonPayload = "{\"temperature\":" + String(t) + 
                             ", \"humidity\":" + String(h) + 
                             ", \"pressure\":" + String(p) + "}";
                             
        int httpResponseCode = http.POST(jsonPayload);
        Serial.print("HTTP code :  ");
        Serial.println(httpResponseCode);
        http.end();
      }
    }
  }

  //Movement detection
  int sensor_output = digitalRead(PIR_SENSOR_OUTPUT_PIN);
  
  if (sensor_output == HIGH) {
    digitalWrite(LED, HIGH); //The ESP32 Led is lightning
    
    if (now - lastAlertTime >= ALERT_COOLDOWN) {
      lastAlertTime = now;
      Serial.println("\n There's an intrusion ! The alert is sent to the Raspberry ... ");

      long duration;
      float distanceCm;
      
      digitalWrite(trigPin, LOW);
      delayMicroseconds(2);
      digitalWrite(trigPin, HIGH);
      delayMicroseconds(10);
      digitalWrite(trigPin, LOW);
      
      duration = pulseIn(echoPin, HIGH);
      distanceCm = duration * SOUND_SPEED / 2; 
      
      Serial.print("Distance de l'intrus : ");
      Serial.print(distanceCm);
      Serial.println(" cm");

      if(WiFi.status() == WL_CONNECTED){
        Serial.println("URL utilisee : " + serverName);
        HTTPClient http;
        http.begin(secureClient, serverName); 
        http.addHeader("x-api-key", apiKey.c_str());
        http.addHeader("Content-Type", "application/json");
        
        //Alert payload 
        String alertPayload = "{\"alert\": \"motion_detected\", \"distance\":" + String(distanceCm) + "}";
                             
        int httpResponseCode = http.POST(alertPayload);
        Serial.print("HTTP code : ");
        Serial.println(httpResponseCode);
        http.end();
      }
    }
  } else {
    digitalWrite(LED, LOW); //The ESP32 led is shut down
  }
}
