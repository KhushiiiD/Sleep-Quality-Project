// ---------------------------------------------------------------------------
// Live ECG (with mod), Heart Rate (smooth BPM), and SpO2 readings
// Plots ECG, BPM, SpO2 in Serial Plotter
// Publishes averaged data to ThingSpeak every 15 s
// Lead-off detection added: prints 0,0,0 if electrodes disconnected
// ---------------------------------------------------------------------------

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "MAX30105.h"
#include "heartRate.h"

// ---------- Wi-Fi / ThingSpeak ----------
const char* WIFI_SSID  = "KJ";
const char* WIFI_PASS  = "kjkris05";
const char* THINGSPEAK_KEY = "46G1PZO7ZVA3YVNM";
const char* THINGSPEAK_HOST = "http://api.thingspeak.com/update";
const unsigned long PUBLISH_INTERVAL_MS = 15000;   // 15 s

// ---------- AD8232 ECG ----------
const int ECG_PIN   = 39;
const int LO_PLUS   = 25;
const int LO_MINUS  = 26;
const float VCC     = 3.3;
const int   ADC_MAX = 4095;
const float SAMPLE_RATE = 250.0;
const unsigned long SAMPLE_US = (unsigned long)(1e6 / SAMPLE_RATE);
unsigned long lastMicros = 0;

float prevVoltage = 0.0, prevHP = 0.0, prevLP = 0.0;
const float HP_CUTOFF = 0.5;   // Hz
const float LP_CUTOFF = 40.0;  // Hz

// ---------- MAX30102 HR + SpO2 ----------
MAX30105 particleSensor;

// Heart rate smoothing
const byte RATE_SIZE = 8;
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;

float smoothHR = 0.0;
int beatAvg = 0;

#define SDA_PIN 21
#define SCL_PIN 22
#define IR_THRESHOLD 50000

// SpO2 buffers
#define SPO2_BUFFER 100
uint32_t irBuffer[SPO2_BUFFER];
uint32_t redBuffer[SPO2_BUFFER];
int spo2Index = 0;

// ---------- Shared ----------
double ecg_sum = 0;
unsigned long ecg_count = 0;
int last_hr_for_publish = 0;
int last_spo2_for_publish = 0;
unsigned long lastPublishMs = 0;

// ---------- Filters ----------
float highPass(float input, float dt) {
  float RC = 1.0 / (2.0 * M_PI * HP_CUTOFF);
  float alpha = RC / (RC + dt);
  float hp = alpha * (prevHP + input - prevVoltage);
  prevVoltage = input;
  prevHP = hp;
  return hp;
}
float lowPass(float input, float dt) {
  float RC = 1.0 / (2.0 * M_PI * LP_CUTOFF);
  float alpha = dt / (RC + dt);
  float lp = prevLP + alpha * (input - prevLP);
  prevLP = lp;
  return lp;
}

// ---------- Wi-Fi ----------
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nConnected to WiFi.");
}

// ---------- ThingSpeak ----------
void publishToThingSpeak(int hr, int spo2_val, float avg_ecg) {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();

  String url = String(THINGSPEAK_HOST) +
               "?api_key=" + THINGSPEAK_KEY +
               "&field1=" + String(hr) +
               "&field2=" + String(spo2_val) +
               "&field3=" + String(avg_ecg, 6);

  HTTPClient http;
  http.begin(url);
  int httpCode = http.GET();
  if (httpCode > 0) Serial.printf("ThingSpeak updated (%d)\n", httpCode);
  else Serial.printf("ThingSpeak failed: %s\n", http.errorToString(httpCode).c_str());
  http.end();
}

// ---------- Setup ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(LO_PLUS, INPUT);
  pinMode(LO_MINUS, INPUT);
  analogSetPinAttenuation(ECG_PIN, ADC_11db);
  analogSetWidth(12);
  lastMicros = micros();

  Serial.println("Starting ECG + MAX30102 integrated system...");

  // MAX30102 setup
  Wire.begin(SDA_PIN, SCL_PIN, 400000);
  if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println("MAX30102 not found! Running ECG only.");
  } else {
    particleSensor.setup();
    particleSensor.setPulseAmplitudeRed(0x1F);
    particleSensor.setPulseAmplitudeGreen(0);
    Serial.println("MAX30102 initialized.");
  }

  connectWiFi();
  lastPublishMs = millis();
}

// ---------- Loop ----------
void loop() {
  unsigned long now = micros();
  if (now - lastMicros >= SAMPLE_US) {
    lastMicros += SAMPLE_US;
    int raw = 0;
    // ---------- Lead-off Detection ----------
    if (digitalRead(LO_PLUS) == HIGH || digitalRead(LO_MINUS) == HIGH) {
      // Leads off → output zeros
      raw = -1;
    } else {
    // ---------- ECG Signal ----------
    raw = analogRead(ECG_PIN);
    if (raw > 0 && raw < ADC_MAX) {
      float voltage = (raw * VCC) / (float)ADC_MAX;
      float dt = 1.0 / SAMPLE_RATE;
      float filtered = lowPass(highPass(voltage, dt), dt);
      float ecg_mod = fabs(filtered);

      ecg_sum += ecg_mod;
      ecg_count++;

      if(raw>4000){
        raw = -1;
      }
    }
    }
      // ---------- MAX30102 readings ----------
      long irValue = particleSensor.getIR();
      long redValue = particleSensor.getRed();

      if (irValue > IR_THRESHOLD) {
        if (checkForBeat(irValue)) {
          long delta = millis() - lastBeat;
          lastBeat = millis();
          float instantBPM = 60.0 / (delta / 1000.0);

          if (instantBPM > 30 && instantBPM < 180) {
            rates[rateSpot++] = (byte)instantBPM;
            rateSpot %= RATE_SIZE;

            beatAvg = 0;
            for (byte i = 0; i < RATE_SIZE; i++) beatAvg += rates[i];
            beatAvg /= RATE_SIZE;
            smoothHR = (smoothHR * 0.65f) + (beatAvg * 0.35f);
            last_hr_for_publish = (int)smoothHR;
          }
        }

        // Simple SpO2 estimation
        irBuffer[spo2Index] = irValue;
        redBuffer[spo2Index] = redValue;
        spo2Index++;
        if (spo2Index >= SPO2_BUFFER) spo2Index = 0;

        float sumIR = 0, sumRed = 0;
        for (int i = 0; i < SPO2_BUFFER; i++) {
          sumIR += irBuffer[i];
          sumRed += redBuffer[i];
        }
        float ratio = sumRed / sumIR;
        float spo2 = 110 - 10 * ratio;
        spo2 = constrain(spo2, 0, 100);
        last_spo2_for_publish = (int)spo2;
      }

      // ---------- Print for Serial Plotter ----------
      Serial.print(raw);
      Serial.print(",");
      Serial.print(smoothHR, 1);
      Serial.print(",");
      Serial.println(last_spo2_for_publish);
    }
  

  // ---------- Periodic ThingSpeak Publish ----------
  if (millis() - lastPublishMs >= PUBLISH_INTERVAL_MS) {
    float avg_ecg = (ecg_count > 0) ? ecg_sum / ecg_count : 0;
    publishToThingSpeak(last_hr_for_publish, last_spo2_for_publish, avg_ecg);

    ecg_sum = 0;
    ecg_count = 0;
    lastPublishMs = millis();
  }

}
