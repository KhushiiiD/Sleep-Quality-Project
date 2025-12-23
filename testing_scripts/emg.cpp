// Define the analog input pin for the EMG sensor's Signal.
const int EMG_PIN = 34; // For ESP32. Use A0 for Arduino Uno.

void setup() {
  // Start serial communication
  Serial.begin(115200);
}

void loop() {
  // Read the raw analog value from the sensor.
  int emgValue = analogRead(EMG_PIN);

  // Print the value.
  Serial.println(emgValue);

  // Small delay for graph readability.
  delay(10); 
}