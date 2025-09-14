// Import Wi-Fi library
#include <WiFi.h>

//Libraries for LoRa
#include <SPI.h>
#include <LoRa.h>

//define the pins used by the LoRa transceiver module
#define SCK 18
#define MISO 19
#define MOSI 23
#define SS 5
#define RST 14
#define DIO0 2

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

// Message to send variable
String satData;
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

// Read LoRa packet and get the sensor readings
void getLoRaData(int packetSize) {

  if (packetSize == 0) return;  //if there's no packet, return

  // Read packet header bytes
  int recipient = LoRa.read();
  byte sender = LoRa.read();
  byte incomingMsgId = LoRa.read();
  byte incomingLength = LoRa.read();

  satData = "";

  while (LoRa.available()) {
    String LoRaData = LoRa.readString();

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
    }
    satData = LoRaData;
  }
}

String stringToHex(const String &input) {
  String hexOutput = "";
  for (size_t i = 0; i < input.length(); i++) {
    // Convert each character to hex
    String hexChar = String(input[i], HEX);
    
    // Ensure each hex representation has 2 digits
    if (hexChar.length() < 2) {
      hexChar = "0" + hexChar; // Pad with leading zero if necessary
    }

    hexOutput += hexChar; // Append hex character
  }
  return hexOutput;
}

void setup() {
  // Initialize Serial Monitor
  Serial.begin(38400);
  startLoRA();
}

void loop() {
  // Check if there are LoRa packets available
  String ls300 = "queue_message ";
  int packetSize = LoRa.parsePacket();

  if (packetSize > 0){
    getLoRaData(packetSize);
    ls300 += stringToHex(satData);
    Serial.println(ls300+ "\n\r");
  }
}
