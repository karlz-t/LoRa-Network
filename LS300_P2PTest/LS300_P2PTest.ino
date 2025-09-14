#include <SPI.h>
#include <LoRa.h>

#define CS 46
#define SCK 47
#define MISO 48
#define MOSI 49
#define RST 24
#define DIO0 51

#define BAND 433E6

byte msgCount = 0;
byte localAddress = 0x01;
byte gateway = 0xFF;

int gatewayRssi;
String readingID;

void startLoRA(){
  int counter;
  SPI.begin(CS);
  LoRa.setPins(CS, RST, DIO0);
  
  while (!LoRa.begin(BAND) && counter < 10){
    Serial.print(".");
    counter++;
    delay(500);
    if (counter == 10){
      Serial.println("Starting LoRa failed!");
      return;
    }
  }
  Serial.println("LoRa Initialization OK!");
  delay(2000);
}

void getLoRaData(int packetSize) {
  
  if (packetSize == 0) return;

  Serial.print("LoRa Packet Received: ");

  int recipient = LoRa.read();
  byte sender = LoRa.read();
  byte incomingMsgID = LoRa.read();
  byte incomingLength = LoRa.read();

  while (LoRa.available()) {
    String LoRaData = LoRa.readString();
    Serial.println(LoRaData);

    if (incomingLength != LoRaData.length()){
      Serial.println("Error: Message length does not match length");
      return;
    }

    if (recipient == localAddress && recipient == 0x01 && sender == gateway){
      // int pos1 ;
      // int pos2 ;
      // int pos3 ;
      // int pos4 ;
      // int pos5 ;
      readingID = incomingMsgID;

      gatewayRssi = LoRa.packetRssi();
      Serial.print("With RSSI: ");
      Serial.println(gatewayRssi);
    }
  }
}

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  startLoRA();
}

void loop() {
  // put your main code here, to run repeatedly:
  getLoRaData(LoRa.parsePacket());
}
