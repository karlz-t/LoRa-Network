// Import Wi-Fi library
#include <WiFi.h>
#include "ESPAsyncWebServer.h"

#include <LittleFS.h>

//Libraries for LoRa
#include <SPI.h>
#include <LoRa.h>

// Libraries to get time from NTP Server
#include <NTPClient.h>
#include <WiFiUdp.h>

//define the pins used by the LoRa transceiver module
#define SCK 18
#define MISO 19
#define MOSI 23
#define SS 5
#define RST 14
#define DIO0 2

//433E6 for Asia
//866E6 for Europe
//915E6 for North America
#define BAND 433E6

byte msgCount = 0;
byte localAddress = 0xFF;

//Sensors
byte airSensor = 0xAA;
byte waterSensor = 0xBB;
byte soilSensor = 0xCC;

// Replace with your network credentials
const char *ssid = "KCK";
const char *password = "iNgeyaa@ODC1";

// Define NTP Client to get time
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP);

// Variables to save date and time
String formattedDate;
String day;
String hour;
String timestamp;
String airTimestamp;
String waterTimestamp;
String soilTimestamp;

// Message to send variable
String satData = "";
byte msgID = 0;

// Initialize variables to get and save LoRa data
int airRssi;
int waterRssi;
int soilRssi;

String airTemperature;
String airHumidity;
String airQI;
String airTVOC;
String airECO2;
String waterTemp;
String waterTurbid;
String waterPH;
String soilN;
String soilP;
String soilK;
String readingID;

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);


// Replaces placeholder with values
String processor(const String &var) {
  //Serial.println(var);
  if (var == "ATEMPERATURE") {
    return airTemperature;
  } else if (var == "AHUMIDITY") {
    return airHumidity;
  } else if (var == "AIRQI") {
    return airQI;
  } else if (var == "AIRTVOC") {
    return airTVOC;
  } else if (var == "AIRECO2") {
    return airECO2;
  } else if (var == "AIRTIMESTAMP") {
    return airTimestamp;
  } else if (var == "AIRRSSI") {
    return String(airRssi);
  } else if (var == "WTEMPERATURE") {
    return waterTemp;
  } else if (var == "TURBIDITY") {
    return waterTurbid;
  } else if (var == "ACIDITY") {
    return waterPH;
  } else if (var == "WATERTIMESTAMP") {
    return waterTimestamp;
  } else if (var == "WATERRSSI") {
    return String(waterRssi);
  }else if (var == "SOILN") {
    return soilN;
  } else if (var == "SOILP") {
    return soilP;
  } else if (var == "SOILK") {
    return soilK;
  } else if (var == "SOILTIMESTAMP") {
    return soilTimestamp;
  } else if (var == "SOILRSSI"){
    return String(soilRssi);
  }
  return String();
}

//Initialize LoRa module
void startLoRA() {
  int counter;
  //SPI LoRa pins
  SPI.begin(SCK, MISO, MOSI, SS);
  //setup LoRa transceiver module
  LoRa.setPins(SS, RST, DIO0);

  while (!LoRa.begin(BAND) && counter < 10) {
    counter++;
    delay(500);
  }
  if (counter == 10) {
    // Increment readingID on every new reading
    return;
  }
  delay(2000);
}

void connectWiFi() {
  // Connect to Wi-Fi network with SSID and password
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(200);
  }
  // Print local IP address and start web server
}

// Read LoRa packet and get the sensor readings
void getLoRaData(int packetSize) {

  if (packetSize == 0) return;  //if there's no packet, return

  // Read packet header bytes
  int recipient = LoRa.read();
  byte sender = LoRa.read();
  byte incomingMsgId = LoRa.read();
  byte incomingLength = LoRa.read();

  while (LoRa.available()) {
    String LoRaData = LoRa.readString();
    // LoRaData format: readingID/temperature&soilMoisture#batterylevel
    // String example: 1/27.43&654#95.34

    if (incomingLength != LoRaData.length()) {
      return;
    }

    if (recipient == localAddress && recipient == 0xFF && sender == airSensor) {  //check source
      // Get readingID, temperature and soil moisture
      int pos1 = LoRaData.indexOf('/');
      int pos2 = LoRaData.indexOf('&');
      int pos3 = LoRaData.indexOf('#');
      int pos4 = LoRaData.indexOf('!');
      int pos5 = LoRaData.indexOf('|');
      readingID = incomingMsgId;
      airTemperature = LoRaData.substring(pos1 + 1, pos2);
      airHumidity = LoRaData.substring(pos2 + 1, pos3);
      airQI = LoRaData.substring(pos3 + 1, pos4);
      airTVOC = LoRaData.substring(pos4 + 1, pos5);
      airECO2 = LoRaData.substring(pos5 + 1, LoRaData.length());

      // Get RSSI
      airRssi = LoRa.packetRssi();
      airTimestamp = getTimeStamp();
    }
    if (recipient == localAddress && recipient == 0xFF && sender == waterSensor) {  //check source
      // Get readingID, temperature and soil moisture
      int pos1 = LoRaData.indexOf('/');
      int pos2 = LoRaData.indexOf('&');
      int pos3 = LoRaData.indexOf('#');
      readingID = incomingMsgId;
      waterTemp = LoRaData.substring(pos1 + 1, pos2);
      waterTurbid = LoRaData.substring(pos2 + 1, pos3);
      waterPH = LoRaData.substring(pos3 + 1, LoRaData.length());

      // Get RSSI
      waterRssi = LoRa.packetRssi();
      waterTimestamp = getTimeStamp();
    }
    if (recipient == localAddress && recipient == 0xFF && sender == soilSensor) {  //check source
      // Get readingID, soil Nitrogen, Phosphorus & Potassium levels
      int pos1 = LoRaData.indexOf('/');
      int pos2 = LoRaData.indexOf('&');
      int pos3 = LoRaData.indexOf('#');
      readingID = incomingMsgId;
      soilN = LoRaData.substring(pos1 + 1, pos2);
      soilP = LoRaData.substring(pos2 + 1, pos3);
      soilK = LoRaData.substring(pos3 + 1, LoRaData.length());

      // Get RSSI
      soilRssi = LoRa.packetRssi();
      soilTimestamp = getTimeStamp();
    }

  }
}

// Function to get date and time from NTPClient
String getTimeStamp() {
  while (!timeClient.update()) {
    timeClient.forceUpdate();
  }
  // The formattedDate comes with the following format:
  // 2018-05-28T16:00:13Z
  // We need to extract date and time
  formattedDate = timeClient.getFormattedTime();

  // Extract date
  int splitT = formattedDate.indexOf("T");
  day = formattedDate.substring(0, splitT);
  // Extract time
  hour = formattedDate.substring(splitT + 1, formattedDate.length() - 1);
  timestamp = day + " " + hour;
  return timestamp;
}

void setup() {
  // Initialize Serial Monitor
  Serial.begin(115200);
  startLoRA();
  connectWiFi();

  if (!LittleFS.begin()) {
    return;
  }
  // Route for root / web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/index.html", String(), false, processor);
  });
  server.on("/airTemperature", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airTemperature.c_str());
  });
  server.on("/airHumidity", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airHumidity.c_str());
  });
  server.on("/airQI", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airQI.c_str());
  });
  server.on("/airTVOC", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airTVOC.c_str());
  });
  server.on("/airECO2", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airECO2.c_str());
  });
  server.on("/airTimestamp", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", airTimestamp.c_str());
  });
  server.on("/airRssi", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", String(airRssi).c_str());
  });
  server.on("/waterTemperature", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", waterTemp.c_str());
  });
  server.on("/waterTurbidity", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", waterTurbid.c_str());
  });
  server.on("/waterPH", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", waterPH.c_str());
  });
  server.on("/waterTimestamp", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", waterTimestamp.c_str());
  });
  server.on("/waterRssi", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send_P(200, "text/plain", String(waterRssi).c_str());
  });
  server.on("/soilN", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/plain", soilN.c_str());
  });
  server.on("/soilP", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/plain", soilP.c_str());
  });
  server.on("/soilK", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/plain", soilK.c_str());
  });
  server.on("/soilTimestamp", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/plain", soilTimestamp.c_str());
  });
  server.on("/soilRssi", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/plain", String(soilRssi).c_str());
  });
  server.on("/winter", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/winter.jpg", "image/jpg");
  });
  server.on("/logo", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(LittleFS, "/logo.png", "image/png");
  });
  
  // Start server
  server.begin();

  // Initialize a NTPClient to get time
  timeClient.begin();
  // Set offset time in seconds to adjust for your timezone, for example:
  // GMT +1 = 3600
  // GMT +8 = 28800
  // GMT -1 = -3600
  // GMT 0 = 0
  timeClient.setTimeOffset(3600);
}

void loop() {
  // Check if there are LoRa packets available
  getLoRaData(LoRa.parsePacket());
  delay(5000);
}
