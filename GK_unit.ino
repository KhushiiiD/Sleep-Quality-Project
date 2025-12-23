/*
 * ESP32 Full Sensor Suite: MPU6050, LM35, and EMG
 *
 * This version reads from three sensors:
 * 1. MPU6050 (Digital I2C): Calibrates and uses a Kalman filter for stable Pitch/Roll.
 * 2. LM35 (Analog): Reads temperature.
 * 3. EMG Sensor (Analog): Reads muscle activity.
 *
 * It prints all data streams to the Serial Monitor in a combined format.
 *
 * Connections for ESP32:
 * --- MPU6050 ---
 * VCC -> ESP32 3.3V
 * GND -> ESP32 GND
 * SCL -> ESP32 GPIO 26
 * SDA -> ESP32 GPIO 25
 *
 * --- LM35 ---
 * Vs  -> ESP32 3.3V
 * Vout-> ESP32 GPIO 34 (ADC Pin)
 * GND -> ESP32 GND
 *
 * --- EMG Sensor ---
 * V+  -> ESP32 3.3V or 5V (Check your sensor's requirement)
 * GND -> ESP32 GND
 * SIG -> ESP32 GPIO 35 (ADC Pin)
 */

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

// Simple Kalman filter class to calculate a stable angle
class Kalman {
public:
    Kalman() {
        // Tunable parameters
        Q_angle = 0.001f;   // Process noise variance for the angle
        Q_bias = 0.003f;    // Process noise variance for the gyro bias
        R_measure = 0.03f;  // Measurement noise variance
        
        angle = 0.0f;       // Reset the angle
        bias = 0.0f;        // Reset the bias
        
        // Initialize the covariance matrix
        P[0][0] = 0.0f;
        P[0][1] = 0.0f;
        P[1][0] = 0.0f;
        P[1][1] = 0.0f;
    }

    // The main filter function
    float getAngle(float newAngle, float newRate, float dt) {
        // Prediction stage
        rate = newRate - bias;
        angle += dt * rate;

        // Update covariance matrix
        P[0][0] += dt * (dt * P[1][1] - P[0][1] - P[1][0] + Q_angle);
        P[0][1] -= dt * P[1][1];
        P[1][0] -= dt * P[1][1];
        P[1][1] += Q_bias * dt;

        // Update stage
        float S = P[0][0] + R_measure;
        float K[2];
        K[0] = P[0][0] / S;
        K[1] = P[1][0] / S;

        float y = newAngle - angle;
        angle += K[0] * y;
        bias += K[1] * y;

        float P00_temp = P[0][0];
        float P01_temp = P[0][1];

        P[0][0] -= K[0] * P00_temp;
        P[0][1] -= K[0] * P01_temp;
        P[1][0] -= K[1] * P00_temp;
        P[1][1] -= K[1] * P01_temp;

        return angle;
    }

private:
    float Q_angle;
    float Q_bias;
    float R_measure;
    float angle;
    float bias;
    float rate;
    float P[2][2];
};

// --- I2C Bus Management ---
TwoWire I2C_MPU = TwoWire(0); // For MPU6050

// --- Sensor Objects ---
Adafruit_MPU6050 mpu;

// --- Analog Pin Definitions ---
const int lm35_pin = 34; // Use GPIO 34 for the LM35's analog output
const int emg_pin = 35;  // Use GPIO 35 for the EMG sensor's analog output

// --- MPU6050 Calibration Variables ---
float accX_offset = 0, accY_offset = 0, accZ_offset = 0;
float gyroX_offset = 0, gyroY_offset = 0, gyroZ_offset = 0;

// --- Kalman Filter Objects ---
Kalman kalmanPitch;
Kalman kalmanRoll;
float pitch = 0, roll = 0;
unsigned long last_filter_time = 0;

// --- Timing Variable for Temperature Reading ---
unsigned long lastTempReadTime = 0;
const long tempReadInterval = 1000; // Read temperature every 1 second
float last_temp_C = 0.0;
float last_temp_F = 0.0;

// Forward declaration
void calibrate_mpu();

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  // Initialize I2C bus for MPU6050
  I2C_MPU.begin(25, 26, 400000);

  Serial.println("\n--- Initializing MPU6050 ---");
  if (!mpu.begin(MPU6050_I2CADDR_DEFAULT, &I2C_MPU)) {
    Serial.println("Failed to find MPU6050 chip on I2C bus (Pins 25, 26)");
    while (1) delay(10);
  }
  Serial.println("MPU6050 Found!");
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_250_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  delay(100);
  calibrate_mpu();
  
  Serial.println("\n--- Analog Sensors Initialized (LM35 & EMG) ---");
  Serial.println("-------------------------------------\n");
  Serial.println("Starting sensor readings...");
  
  last_filter_time = micros();
}

void calibrate_mpu() {
  Serial.println("\n--- MPU6050 Calibration ---");
  Serial.println("Place the sensor on a flat, stable surface.");
  Serial.println("Calibration will begin in 5 seconds. Do not move the sensor.");
  delay(5000);
  Serial.println("Calibrating... Please wait.");

  const int num_samples = 1000;
  float accX_sum = 0, accY_sum = 0, accZ_sum = 0;
  float gyroX_sum = 0, gyroY_sum = 0, gyroZ_sum = 0;

  for (int i = 0; i < num_samples; i++) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    accX_sum += a.acceleration.x;
    accY_sum += a.acceleration.y;
    accZ_sum += a.acceleration.z;
    gyroX_sum += g.gyro.x;
    gyroY_sum += g.gyro.y;
    gyroZ_sum += g.gyro.z;
    delay(3);
  }

  accX_offset = accX_sum / num_samples;
  accY_offset = accY_sum / num_samples;
  accZ_offset = (accZ_sum / num_samples) - 9.81;
  gyroX_offset = gyroX_sum / num_samples;
  gyroY_offset = gyroY_sum / num_samples;
  gyroZ_offset = gyroZ_sum / num_samples;

  Serial.println("Calibration complete!");
}

void loop() {
  // --- 1. Read and Process MPU6050 Data ---
  sensors_event_t a, g, temp_mpu;
  mpu.getEvent(&a, &g, &temp_mpu);

  float accX = a.acceleration.x - accX_offset;
  float accY = a.acceleration.y - accY_offset;
  float accZ = a.acceleration.z - accZ_offset;

  float gyroX = (g.gyro.x - gyroX_offset) * 180 / M_PI;
  float gyroY = (g.gyro.y - gyroY_offset) * 180 / M_PI;
  
  // --- 2. Run Kalman Filter for stable Pitch/Roll ---
  unsigned long current_time = micros();
  float dt = (current_time - last_filter_time) / 1000000.0f;
  last_filter_time = current_time;

  float pitch_acc = atan2(accY, sqrt(accX * accX + accZ * accZ)) * 180.0 / M_PI;
  float roll_acc = atan2(-accX, accZ) * 180.0 / M_PI;
  
  pitch = kalmanPitch.getAngle(pitch_acc, gyroX, dt);
  roll = kalmanRoll.getAngle(roll_acc, gyroY, dt);

  // --- 3. Read and Process LM35 Data (periodically) ---
  if (millis() - lastTempReadTime > tempReadInterval) {
    lastTempReadTime = millis();
    
    float rawValue = analogRead(lm35_pin);
    float millivolts = (rawValue / 4095.0) * 3300.0;
    float tempC = millivolts / 10.0;

    last_temp_C = tempC;
    last_temp_F = (last_temp_C * 9.0 / 5.0) + 32.0;
  }

  // --- 4. Read EMG Sensor Data ---
  float emg_activity = analogRead(emg_pin);

  // --- 5. Print Data ---
  // To see all data again, comment out the line below and uncomment the block.
  Serial.println(emg_activity);

  //--- Full Data Printout (for Serial Monitor) ---
  Serial.print("Drifting Acc(X,Y,Z): ");
  Serial.print(accX, 2);
  Serial.print(", ");
  Serial.print(accY, 2);
  Serial.print(", ");
  Serial.print(accZ, 2);

  Serial.print(" | Stable Pitch/Roll: ");
  Serial.print(pitch, 2);
  Serial.print(", ");
  Serial.print(roll, 2);

  Serial.print(" | Temp: ");
  Serial.print(last_temp_C, 2); Serial.print(" C");

  Serial.print(" | EMG_Activity: ");
  Serial.println(emg_activity);

  delay(50); 
}

