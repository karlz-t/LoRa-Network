//Communication Libraries
#include <Wire.h>
#include <SPI.h>

//LoRa Library
#include <LoRa.h>

//Air Quality Sensor Library
#include <SparkFun_ENS160.h>
#include <Adafruit_AHTX0.h>

//TinyGPS+ Module Library
#include <TinyGPS++.h>

//Pin definition for GPS Module
#define RXD_GPS 33
#define TXD_GPS 32

//GPS Module Baud rate
#define GPS_BAUD 9600

//Pin definition for LoRa transceiver module
#define SCK 18
#define MISO 19
#define MOSI 23
#define SS 5
#define RST 14
#define DIO0 2

//Frequency band
#define BAND 433E6

//ENS160 & AHT21 pins
#define SDA 21
#define SCL 22

SparkFun_ENS160 myENS;
Adafruit_AHTX0 myAHT;
TinyGPSPlus gps; 
int ensStatus;

HardwareSerial gpsSerial(2);

String LoRaMessage = "";

String sensorType = "S:A";

byte readingID = 0;
byte localAddress = 0xAA;
byte gateway = 0xFF;

//air quality parameters
int airTVOC = 0;
int airECO2 = 0;
int airQI=0;
int temperature = 0;
int humidity = 0;
double latitude;
double longitude;
String location;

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

void startAirQualitySensor(){
  Wire.begin();
  if(!myENS.begin())
	{
		Serial.println("Could not communicate with the ENS160, check wiring.");
		while(1);
	}
  if(myENS.setOperatingMode(SFE_ENS160_RESET)){
		Serial.println("ENS160 Ready.");
  }
	delay(100);
  myENS.setOperatingMode(SFE_ENS160_STANDARD);
  ensStatus = myENS.getFlags();
	Serial.print("Gas Sensor Status Flag (0 - Standard, 1 - Warm up, 2 - Initial Start Up): ");
	Serial.println(ensStatus);
  delay(500);

  if (!myAHT.begin()) {
    Serial.println("Could not find AHT? Check wiring");
    while (1) {
      delay(10);
  }
  Serial.println("AHT Sensor: Found");
  delay(500);
  }
}

void getReadings(){
  sensors_event_t humidity1, temp;
  myAHT.getEvent(&humidity1, &temp);// populate temp and humidity objects with fresh data
  temperature = (temp.temperature);
  humidity = (humidity1.relative_humidity);

  if(myENS.checkDataStatus()){
    airQI = myENS.getAQI();
    airTVOC = myENS.getTVOC();
    airECO2 = myENS.getECO2();
  }
  while (gpsSerial.available()>0){
    gps.encode(gpsSerial.read());
  }

  if (gps.location.isUpdated()){
    latitude = gps.location.lat();
    longitude = gps.location.lng();

    location = String(abs(latitude), 5);
    location += (latitude >=0) ? 'N':'S';
    location += String(abs(longitude), 5);
    location += (longitude >=0) ? 'E':'W';
  }

  Serial.println("Air Quality Index (1-5): " + (String)airQI);
  Serial.println("Total Volatile Organic Compounds: " + (String)airTVOC + "ppb");
  Serial.println("CO2 Concentration: " + (String)airECO2 + "ppm");
  Serial.println("Ambiant Temperature: " +(String)temperature+ " degC");
  Serial.println("Relative Humidity: " +(String)humidity+ "%");
  Serial.println("Gas Sensor Status Flag (0 - Standard, 1 - Warm up, 2 - Initial Start Up): " +(String)myENS.getFlags());
  Serial.println();
  delay(200);
}

void sendReadings() {

  String values = String(temperature) + "," + String(humidity) + "," + String(airECO2) + "," + String(airTVOC) + "," + String(airQI);
  //Send LoRa packet to receiver
  
  LoRaMessage = sensorType + ";" + "L:" + location + ";" + "V:" + values;

  LoRa.beginPacket();
  LoRa.write(gateway);
  LoRa.write(localAddress);
  LoRa.write(readingID);
  LoRa.write(LoRaMessage.length());
  LoRa.print(LoRaMessage);
  LoRa.endPacket();
  readingID++;

  Serial.print("Sending packet: ");
  Serial.println(readingID);
  Serial.println("Sent Message: " + LoRaMessage);

}

void setup() {
  Serial.begin(115200);
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, RXD_GPS, TXD_GPS);
  startAirQualitySensor();
  startLoRA();
}
 
void loop() {
  getReadings();
  sendReadings();
  delay(10000);
}