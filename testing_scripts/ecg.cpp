// The AD8232 OUTPUT pin is connected to GPIO 34 on the ESP32
const int EMG_PIN = 34;

void setup() {
  // Start serial communication at 115200 bits per second
  Serial.begin(115200);
}

void loop() {
  // Read the analog value from the sensor. 
  // The ESP32's ADC has a 12-bit resolution, so values range from 0 to 4095.
  int emgValue = analogRead(EMG_PIN);

  // Print the raw value to the serial port.
  Serial.println(emgValue);

  // A small delay to make the plotter graph readable and not overwhelm it.
  delay(10); 
}

/*
AD8232 Pin	ESP32 Pin	Description
3.3V	3V3	Power Supply (Use the 3.3V pin)
GND	GND	Ground
OUTPUT	GPIO 34	Analog Output Signal
*/