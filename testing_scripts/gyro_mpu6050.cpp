/*
 * MPU6050 Sensor Fusion (Complementary Filter) and Linear Acceleration
 *
 * This sketch fuses Gyroscope and Accelerometer data to calculate a stable 
 * orientation (Pitch/Roll) and then removes the 9.81 m/s^2 gravity vector 
 * AND the sensor's static bias from the accelerometer data.
 *
 * This should result in Linear Acceleration settling near 0.0 when stationary.
 *
 * Required Libraries (Install via Arduino IDE Library Manager):
 * - Adafruit MPU6050
 * - Adafruit Unified Sensor
 * - Adafruit BusIO
 *
 * Connections for ESP32:
 * MPU6050 VCC -> ESP32 3.3V
 * MPU6050 GND -> ESP32 GND
 * MPU6050 SCL -> ESP32 GPIO 26 (SCL)
 * MPU6050 SDA -> ESP32 GPIO 25 (SDA)
 */

#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>

// --- I2C and Sensor Setup ---
Adafruit_MPU6050 mpu;

// --- Filter Parameters ---
// ALPHA = 0.96 (96% Gyro, 4% Accel Correction). Retained for fast response during movement.
const float ALPHA = 0.90; 
const float G_FORCE = 9.81; // Gravity constant in m/s^2
// INCREASED: Dead-band Threshold (m/s^2). Raised to suppress motion residuals up to ~0.8 m/s^2.
const float LINEAR_ACCEL_THRESHOLD = 0.8; 

// --- Calibration Variables (Accel & Gyro Offsets) ---
float accX_offset = 0;
float accY_offset = 0;
float accZ_offset = 0; 

float gyroX_offset = 0;
float gyroY_offset = 0;
float gyroZ_offset = 0;

// --- Complementary Filter Variables ---
float pitch_angle = 0;
float roll_angle = 0;

// Used for time tracking
long last_time = 0;


void calibrate_sensors() {
  Serial.println("\n--- MPU6050 Calibration ---");
  Serial.println("Place the sensor on a flat, stable surface.");
  Serial.println("Calibration will begin in 5 seconds. Do not move the sensor.");
  delay(5000);
  Serial.println("Calibrating... Please wait.");

  const int num_samples = 2000; // Increased samples for better average
  float accX_sum = 0;
  float accY_sum = 0;
  float accZ_sum = 0;
  float gyroX_sum = 0;
  float gyroY_sum = 0;
  float gyroZ_sum = 0;

  for (int i = 0; i < num_samples; i++) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    
    accX_sum += a.acceleration.x;
    accY_sum += a.acceleration.y;
    accZ_sum += a.acceleration.z;
    gyroX_sum += g.gyro.x;
    gyroY_sum += g.gyro.y;
    gyroZ_sum += g.gyro.z;
    delay(2); // Reduced delay for faster sampling
  }

  // Calculate and store Accel Offsets (Bias Removal)
  // This removes the sensor's constant factory bias (non-gravity related)
  accX_offset = accX_sum / num_samples;
  accY_offset = accY_sum / num_samples;
  accZ_offset = (accZ_sum / num_samples) - G_FORCE; // Remove G_FORCE from Z to find bias

  // Calculate and store Gyro Offsets (Drift Removal)
  gyroX_offset = gyroX_sum / num_samples;
  gyroY_offset = gyroY_sum / num_samples;
  gyroZ_offset = gyroZ_sum / num_samples;

  Serial.println("Calibration complete!");
  Serial.println("-------------------------------------");

  // --- FIX: FORCE INITIAL ANGLE TO ZERO ---
  // We assume the final calibrated bias already accounts for the initial flat position
  // and force the filter's starting angles to zero to eliminate constant residuals.
  roll_angle = 0.0;
  pitch_angle = 0.0;

  Serial.print("Initial Roll: "); Serial.print(roll_angle);
  Serial.print(" | Initial Pitch: "); Serial.println(pitch_angle);
  
  Serial.println("Filter primed. Starting data output.");
  Serial.println("-------------------------------------\n");

  // Set the loop timing reference
  last_time = millis();
}


void setup() {
  Serial.begin(115200);
  // Using the previously confirmed custom I2C pins (GPIO 25/SDA, 26/SCL)
  Wire.begin(25, 26, 400000); 

  // Initialize MPU6050
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip");
    // If initialization fails, print error and enter infinite loop
    while (1) {
      delay(10);
    }
  }
  Serial.println("MPU6050 Found!");

  // Set sensor configurations
  // NOTE: If you are seeing values > 9.81 m/s^2 when moving, it means the 
  // movement exceeds 1G, which is expected during swift actions.
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setGyroRange(MPU6050_RANGE_250_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  delay(100);

  // Run the calibration function
  calibrate_sensors();

  // Updated header format for clarity in the serial monitor
  Serial.println("Time_ms,Linear_AccX,Linear_AccY,Linear_AccZ,Roll_Angle,Pitch_Angle");
}


void loop() {
  // Calculate delta time (dt) since last loop iteration in seconds
  long current_time = millis();
  float dt_seconds = (current_time - last_time) / 1000.0;
  last_time = current_time;

  // Get new sensor events with the readings
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  // --- 1. Apply Calibration Offsets ---
  // Gyroscope Offset Removal
  float gyroX_rate = g.gyro.x - gyroX_offset; // Corrected Gyro X (Pitch rate)
  float gyroY_rate = g.gyro.y - gyroY_offset; // Corrected Gyro Y (Roll rate)
  
  // Accelerometer Offset Removal (Bias-corrected Accel data)
  float corrected_accX = a.acceleration.x - accX_offset;
  float corrected_accY = a.acceleration.y - accY_offset;
  float corrected_accZ = a.acceleration.z - accZ_offset;


  // --- 2. Complementary Filter for Roll and Pitch ---
  
  // A) Integrate Gyroscope rate to get estimated angle change
  float gyro_pitch_est = pitch_angle + gyroX_rate * dt_seconds;
  float gyro_roll_est = roll_angle + gyroY_rate * dt_seconds;

  // B) Calculate angle from Accelerometer (ArcTan formula, using corrected accel data)
  float acc_roll_angle = atan2(corrected_accY, corrected_accZ) * 180.0 / PI;
  float acc_pitch_angle = atan2(-corrected_accX, sqrt(corrected_accY * corrected_accY + corrected_accZ * corrected_accZ)) * 180.0 / PI;

  // C) Combine (Fuse) Gyro (fast) and Accel (slow correction)
  // angle = (ALPHA * gyro_estimated_angle) + ( (1-ALPHA) * accel_angle )
  roll_angle = ALPHA * gyro_roll_est + (1.0 - ALPHA) * acc_roll_angle;
  pitch_angle = ALPHA * gyro_pitch_est + (1.0 - ALPHA) * acc_pitch_angle;


  // --- 3. Remove Gravity to Find Linear Acceleration ---
  
  // Calculate the projected gravity components (G_x, G_y, G_z) using the stable angles
  float roll_rad = roll_angle * PI / 180.0;
  float pitch_rad = pitch_angle * PI / 180.0;

  float G_x = G_FORCE * sin(pitch_rad);
  float G_y = G_FORCE * sin(roll_rad) * cos(pitch_rad);
  float G_z = G_FORCE * cos(roll_rad) * cos(pitch_rad);
  
  // Subtract the calculated gravity components from the corrected accelerometer readings
  // This leaves only the linear acceleration due to motion.
  float linear_accX = corrected_accX - G_x;
  float linear_accY = corrected_accY - G_y;
  float linear_accZ = corrected_accZ - G_z;

  // --- 4. Apply Dead-band Filter (Final Cleanup) ---
  // If the linear acceleration is below the threshold, set it to zero.
  if (abs(linear_accX) < LINEAR_ACCEL_THRESHOLD) linear_accX = 0.0;
  if (abs(linear_accY) < LINEAR_ACCEL_THRESHOLD) linear_accY = 0.0;
  // Z-axis is trickier, but we'll apply the dead-band for consistency
  if (abs(linear_accZ) < LINEAR_ACCEL_THRESHOLD) linear_accZ = 0.0;


  // --- 5. Print the results using the requested format ---
  Serial.print(current_time);
  Serial.print(", X: ");
  Serial.print(linear_accX, 4);  // Linear Accel X 
  Serial.print(", Y: ");
  Serial.print(linear_accY, 4);  // Linear Accel Y
  Serial.print(", Z: ");
  Serial.print(linear_accZ, 4);  // Linear Accel Z
  Serial.print(", Roll: ");
  Serial.print(roll_angle, 2);   // Roll angle (degrees)
  Serial.print(", Pitch: ");
  Serial.println(pitch_angle, 2); // Pitch angle (degrees)

  // Stick to 10ms delay for 100 Hz data rate
  delay(50); 
}
