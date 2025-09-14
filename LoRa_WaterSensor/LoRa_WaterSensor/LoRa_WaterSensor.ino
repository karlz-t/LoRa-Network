//Communication Libraries
#include <SPI.h>
#include <ArduinoJson.h>

//LoRa Library
#include <LoRa.h>

//Temperature Library
#include <OneWire.h>
#include <DallasTemperature.h>

//Pin definition for LoRa transceiver module
#define DIO0 2
#define SS 13
#define RST 17
#define SCK 18
#define MOSI 19
#define MISO 23

//Frequency band
#define BAND 433E6

//Sensor Pin Order: 1. Temperature, 2. Turbidity, 3. pH
#define TEMPSens 32
#define TURBIDSens 36
#define PHSens 39

//oneWire instance to communicate with DS18B20
OneWire oneWire(TEMPSens);

//oneWire reference to Dallas Temperature Sensor
DallasTemperature sensors(&oneWire);

String LoRaMessage = "";

String sensorType = "S:W";
String sensorLocation = "4.01N9.69E";

byte readingID = 0;
byte localAddress = 0xBB;
byte gateway = 0xFF;

//Water quality parameters
float voltReading;
int pHVal;
int tempVal;
int turbidVal;

void startLoRA(){
  int counter;
  //SPI LoRa pins
  SPI.begin(SCK, MISO, MOSI, SS);
  //setup LoRa transceiver module
  LoRa.setPins(SS, RST, DIO0);

  while (!LoRa.begin(BAND) && counter < 10) {
    Serial.print(".");
    counter++;
    delay(500);
  }
  if (counter == 10) {
    // Increment readingID on every new reading
    Serial.println("Starting LoRa failed!"); 
  }
  Serial.println("LoRa Initialization OK!");
  delay(2000);
}

float analog2Volt(int pin){
  int sensorValue = analogRead(pin);
  float voltage = sensorValue * (3.3/4096);
  return voltage;
}

void getReadings(){

  //pH Value
  voltReading = analog2Volt(PHSens);
  Serial.println("Equivalent Voltage Value to Substance pH: " + (String)voltReading);
  pHVal = 7 + ((1.65-voltReading)/0.236);
  delay(100);

  //Turbidity value
  voltReading = analog2Volt(TURBIDSens);
  Serial.println("Equivalent Voltage Value to Substance Turbidity: " + (String)voltReading);
  turbidVal = map(voltReading, 0, 2.25, 5, 1);
  delay(100);

  //Temperature value
  sensors.requestTemperatures();
  tempVal = sensors.getTempCByIndex(0);
  Serial.println("Temperature in degree Celsius " + (String)tempVal);
  delay(1000);

}

void sendReadings(){
  
  String values = "/" + String(tempVal) + "/" + String(turbidVal) + "/" + String(pHVal);

  LoRaMessage = sensorType + ";" + "L:" + sensorLocation + ";" + "V:" + values;

  //Send LoRa packet to receiver
  LoRa.beginPacket();
  LoRa.write(gateway);
  LoRa.write(localAddress);
  LoRa.write(readingID);
  LoRa.write(LoRaMessage.length());
  LoRa.print(LoRaMessage);
  LoRa.endPacket();
  readingID++;

  Serial.println("Sending packet: " + (String)readingID);
  Serial.println("Sent Message: " + LoRaMessage);
}

void setup() {
  Serial.begin(115200);
  sensors.begin();
  startLoRA();
}

void loop() {
  getReadings();
  sendReadings();
  delay(10000);
}
