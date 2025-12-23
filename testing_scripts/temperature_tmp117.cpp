/*
 * ESP32 code for the TMP117 High-Accuracy Temperature Sensor
 *
 * This sketch reads the temperature from a TMP117 sensor and provides a simple
 * software offset for calibration against a known reference.
 *
 * How it works:
 * 1.  Initialization: In setup(), it connects to the TMP117 sensor via I2C.
 * The sensor is already factory-calibrated for high accuracy.
 * 2.  Calibration Offset: A variable 'temperature_offset' is provided.
 * You can change this value if you need to align the sensor's readings
 * with a specific reference thermometer. By default, it's 0.0.
 * 3.  Reading Temperature: In the loop(), the code reads the temperature in
 * Celsius, applies the calibration offset, and prints the final value
 * to the Serial Monitor. It also prints the value in Fahrenheit.
 *
 * Required Libraries (Install via Arduino IDE Library Manager):
 * - Adafruit TMP117
 * - Adafruit Unified Sensor
 *
 * Connections for ESP32:
 * TMP117 VCC -> ESP32 3.3V
 * TMP117 GND -> ESP32 GND
 * TMP117 SCL -> ESP32 GPIO 22 (SCL)
 * TMP117 SDA -> ESP32 GPIO 21 (SDA)
 */

#include <Wire.h>
#include <Adafruit_TMP117.h>
#include <Adafruit_Sensor.h>

// Create a TMP117 sensor object
Adafruit_TMP117 tmp117 = Adafruit_TMP117();

// --- Calibration Offset ---
// The TMP117 is factory-calibrated. Change this value only if you want to
// align its readings with a more precise reference source.
// Example: If your reference shows 25.5°C and the TMP117 shows 25.4°C,
// set this offset to 0.1 to correct the reading.
const float temperature_offset = 0.1; // Default is 0.0

void setup() {
  Serial.begin(115200);
  while (!Serial) {
    delay(10); // Wait for serial console to open
  }

  Serial.println("\n--- Adafruit TMP117 High-Accuracy Temperature Sensor ---");

  // Initialize the sensor
  if (!tmp117.begin()) {
    Serial.println("Failed to find TMP117 chip. Check wiring!");
    while (1) {
      delay(10);
    }
  }
  Serial.println("TMP117 Found!");

  // You can also set different measurement modes if needed.
  // Default is TMP117_CONTINUOUS_CONVERSION, which is fine for most uses.
  // tmp117.setMeasurementMode(TMP117_ONE_SHOT);

  Serial.println("----------------------------------------------------");
}

void loop() {
  // Get a new sensor event
  sensors_event_t temp;
  tmp117.getEvent(&temp);

  // Read the raw temperature in Celsius from the event
  float temperature_C = temp.temperature;

  // Apply the calibration offset
  float calibrated_temp_C = temperature_C + temperature_offset;

  // Convert the calibrated Celsius value to Fahrenheit
  float calibrated_temp_F = (calibrated_temp_C * 9.0 / 5.0) + 32.0;

  // Print the results to the Serial Monitor
  Serial.print("Temperature: ");
  Serial.print(calibrated_temp_C, 4); // Print with 4 decimal places for precision
  Serial.print(" °C   |   ");
  Serial.print(calibrated_temp_F, 4);
  Serial.println(" °F");

  delay(1000); // Wait a second between readings
}
