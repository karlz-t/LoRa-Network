//Communication Libraries
#include <SPI.h>

//LoRa Library
#include <LoRa.h>

//Pin Definition for LoRa modem
#define DIO0 2
#define SS 13
#define RST 17
#define SCK 18
#define MOSI 19
#define MISO 23

//Pin definition for RS485 module
#define RE 16
#define DE 4

HardwareSerial mod(2);

//Frequency band
#define BAND 433E6

//const byte code
const byte nitro[] = {0x01, 0x03, 0x00, 0x1e, 0x00, 0x01, 0xe4, 0x0c};
const byte phos[] = {0x01, 0x03, 0x00, 0x1f, 0x00, 0x01, 0xb5, 0xcc};
const byte pota[] = {0x01, 0x03, 0x00, 0x20, 0x00, 0x01, 0x85, 0xc0};

byte values[11], val1, val2, val3;

String LoRaMessage = "";

byte readingID = 0;
byte localAddress = 0xCC;
byte gateway = 0xFF;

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

byte readNutrient(const byte* nutrient) {
  digitalWrite(DE, HIGH);
  digitalWrite(RE, HIGH);
  delay(10);
  if (mod.write(nutrient, sizeof(nutrient)) == 8) {
    digitalWrite(DE, LOW);
    digitalWrite(RE, LOW);
    for (byte i = 0; i < 7; i++) {
      values[i] = mod.read();
      Serial.print(values[i], HEX);
    }
    Serial.println();
  }
  return values[4];
}

void getReadings(){
  //Nitrogren Value
  val1 = readNutrient(nitro);
  //Phosphorus Value
  val2 = readNutrient(phos);
  //Potassium Value
  val3 = readNutrient(pota);
}

void sendReadings(){
  LoRaMessage = "/" + String(val1) + "&" + String(val2) + "#" + String(val3);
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
  mod.begin(9600, SERIAL_8N1, 26, 27);
  pinMode(RE, OUTPUT);
  pinMode(DE, OUTPUT);
  startLoRA();
  Serial.println("Soil Quality Sensor");

}

void loop() {
  getReadings();
  sendReadings();
  delay(10000);
}
