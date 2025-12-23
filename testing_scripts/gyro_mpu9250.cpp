#include "MPU9250.h"

// Create an MPU9250 object
// The default I2C address is 0x68
MPU9250 mpu(Wire, 0x68);

int status;

void setup() {
  // Start serial communication
  Serial.begin(115200);
  while(!Serial) {}

  Serial.println("Starting MPU-9250 Test...");

  // Start the I2C bus
  Wire.begin(25, 26, 400000);
  //GPIO 26 (SCL) and GPIO 25 (SDA)
  delay(2000);

  // Initialize the MPU-9250 sensor
  // The 'begin' function returns a status value
  status = mpu.begin();

  if (status < 0) {
    Serial.println("MPU-9250 setup failed. Check your wiring!");
    Serial.print("Status: ");
    Serial.println(status);
    while (1) {} // Halt the program
  }

  Serial.println("MPU-9250 is online!");
  delay(500);
}

void loop() {
  // Read all sensor data
  mpu.readSensor();

  // --- Accelerometer Data ---
  Serial.print("Accel X: ");
  Serial.print(mpu.getAccelX_mss(), 4); // m/s^2
  Serial.print("\t");
  Serial.print("Accel Y: ");
  Serial.print(mpu.getAccelY_mss(), 4);
  Serial.print("\t");
  Serial.print("Accel Z: ");
  Serial.print(mpu.getAccelZ_mss(), 4);
  Serial.println();

  // --- Gyroscope Data ---
  Serial.print("Gyro X: ");
  Serial.print(mpu.getGyroX_rads(), 4); // rad/s
  Serial.print("\t");
  Serial.print("Gyro Y: ");
  Serial.print(mpu.getGyroY_rads(), 4);
  Serial.print("\t");
  Serial.print("Gyro Z: ");
  Serial.print(mpu.getGyroZ_rads(), 4);
  Serial.println();

  // --- Magnetometer Data ---
  Serial.print("Mag X: ");
  Serial.print(mpu.getMagX_uT(), 4); // microTeslas
  Serial.print("\t");
  Serial.print("Mag Y: ");
  Serial.print(mpu.getMagY_uT(), 4);
  Serial.print("\t");
  Serial.print("Mag Z: ");
  Serial.print(mpu.getMagZ_uT(), 4);
  Serial.println();
  
  Serial.println("------------------------------------");

  delay(1000); // Update once per second
}