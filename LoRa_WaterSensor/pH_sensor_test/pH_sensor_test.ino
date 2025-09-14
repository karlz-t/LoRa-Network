int pH_Value; 
float Voltage;
 
void setup() 
{ 
  Serial.begin(115200);
  pinMode(pH_Value, INPUT); 
} 
 
void loop() 
{ 
  pH_Value = analogRead(4); 
  Serial.println("Analog Reading: " + (String)pH_Value);
  Voltage = pH_Value * (5 / 4095.0); 
  Serial.println("Equivalent voltage: " + (String)Voltage); 
  delay(500); 
}
