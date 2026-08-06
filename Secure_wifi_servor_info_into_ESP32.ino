#include <Preferences.h>

Preferences preferences;

/*
Note for the user :
While uploading the code, you need to press the BOOT button on the ESP32 when you see "connecting...." on the output board (because our ESP32 is capricious)
When it's uploaded, if you doesn't see anything in the serial monitor, press the RST button on the ESP32. It should display the text after that, if not it means that there's a problem.
*/


void setup() {
  Serial.begin(9600); //Universal baud rate, it avoids display bugs and it's more than ok to just read text
  delay(1000);
  
  //Opening the secret chest on the ESP32
  preferences.begin("wifi_data", false); 
  //Saving WiFi and its password in it
  preferences.putString("ssid", "TP-Link_DF15");
  preferences.putString("password", "36988587");
  //Closing the ESP32 chest
  preferences.end();

  //Saving server name and API key in it
  preferences.begin("Server_data", false);
  preferences.putString("apikey", "HATROP25#jzoapo5");
  preferences.putString("server_name", "https://192.168.0.107/measurements");
  //Closing the ESP32 chest
  preferences.end();

  Serial.println("All done. Everything is saved ! ");
}

void loop() {
  //Nothing to add here
}
