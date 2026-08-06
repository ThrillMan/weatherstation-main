// HC-SR501 PIR Motion Sensor with ESP8266 (Serial Output Only)

int pirPin = D2;   // PIR sensor output pin
int pirState = LOW; // Current PIR state

void setup() {
  pinMode(pirPin, INPUT);     // Set PIR as input
  Serial.begin(9600);       // Start Serial Monitor
}

void loop() {
  int motion = digitalRead(pirPin); // Read PIR sensor state

  if (motion == HIGH) {
    if (pirState == LOW) {
      Serial.println("Motion detected!");
      pirState = HIGH;
    }
  } else {
    if (pirState == HIGH) {
      Serial.println("Motion ended!");
      pirState = LOW;
    }
  }
}
