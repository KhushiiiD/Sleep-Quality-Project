#include <Wire.h>
#include "MAX30105.h" // SparkFun library for MAX30102/5
#include "spo2_algorithm.h" // SpO2 calculation algorithm

// Create a sensor object
MAX30105 particleSensor;

// --- SpO2 Algorithm Variables ---
uint32_t irBuffer[100]; // Buffer for IR LED data
uint32_t redBuffer[100]; // Buffer for Red LED data
int32_t bufferLength;
int32_t spo2; // Calculated SpO2 value
int8_t validSPO2; // Flag to indicate if SpO2 is valid
int32_t heartRate; // Calculated heart rate value
int8_t validHeartRate; // Flag to indicate if heart rate is valid

void setup() {
  Serial.begin(115200);
  Serial.println("Initializing MAX30102 SpO2 Sensor...");
  Wire.begin(19, 18, 400000);

  // Initialize sensor
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) { // Use default I2C port, 400kHz speed
    Serial.println("MAX30102 was not found. Please check wiring/power.");
    while (1);
  }

  Serial.println("Sensor found! Place your finger on the sensor.");

  // Configuration for SpO2 mode
  byte ledBrightness = 60; // 0-255. Start with a medium value.
  byte sampleAverage = 4; // 1, 2, 4, 8, 16, 32
  byte ledMode = 2; // 2 = Red + IR for SpO2
  int sampleRate = 400; // 50, 100, 200, 400, 800, 1000, 1600, 3200
  int pulseWidth = 411; // 69, 118, 215, 411
  int adcRange = 4096; // 2048, 4096, 8192, 16384

  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);
}

void loop() {
  bufferLength = 100; // Read the last 100 samples

  // Read the latest samples from the sensor
  for (byte i = 0; i < bufferLength; i++) {
    while (particleSensor.available() == false) {
      particleSensor.check(); // Check the sensor for new data
    }
    redBuffer[i] = particleSensor.getFIFOIR(); // Oddly, IR is Red for this library
    irBuffer[i] = particleSensor.getFIFORed(); // and Red is IR
    particleSensor.nextSample(); // Advance to the next sample
  }

  // Calculate heart rate and SpO2 after gathering samples
  maxim_heart_rate_and_oxygen_saturation(irBuffer, bufferLength, redBuffer, &spo2, &validSPO2, &heartRate, &validHeartRate);

  // Print the results
  if (validHeartRate && validSPO2) {
    Serial.print("Heart Rate (bpm): ");
    Serial.print(heartRate);
    Serial.print(" | ");
    Serial.print("SpO2 (%): ");
    Serial.println(spo2);
  } else {
    Serial.println("--> Calculating... Place finger firmly and hold still.");
  }
}
/*
MAX30102 Pin	ESP32 Pin	Description
VIN	3V3	Power Supply (Use the 3.3V pin)
GND	GND	Ground
SCL	GPIO 18	I2C Clock Pin
SDA	GPIO 19	I2C Data Pin
INT	GPIO 4	Interrupt Pin (Optional but recommended)

*/