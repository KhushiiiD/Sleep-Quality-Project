#define LED_PIN 2

void setup() {
  // Initialize the digital pin as an output.
  pinMode(LED_PIN, OUTPUT);
}

void loop() {
  digitalWrite(LED_PIN, HIGH);  // Turn the LED on (HIGH is the voltage level)
  delay(1000);                      // Wait for a second
  digitalWrite(LED_PIN, LOW);   // Turn the LED off by making the voltage LOW
  delay(1000);                      // Wait for a second
}
