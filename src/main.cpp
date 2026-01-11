/*
 * Project: Smart Environmental Monitoring System (EE535 Microproject)
 * Hardware: ESP32, DHT11/22, 5 LEDs, Potentiometer, 3 Buttons
 */

#include <DHT.h>

// ------------------- Pin Definitions [cite: 27-29] -------------------
#define DHTPIN 23
#define DHTTYPE DHT22   // Change to DHT22 if needed
#define POT_PIN 34
#define LED1_PIN 5      // Green
#define LED2_PIN 18     // Green
#define LED3_PIN 19     // Yellow
#define LED4_PIN 21     // Orange
#define LED5_PIN 22     // Red
#define BTN_MODE_PIN 25
#define BTN_LED_PIN 26
#define BTN_POWER_PIN 27

// ------------------- Constants & Globals -------------------
DHT dht(DHTPIN, DHTTYPE);

// System States
bool systemOn = true;         // ON/OFF Command State
bool isTempMode = true;       // true=Temp, false=Humid [cite: 46]
bool isThresholdMode = true;  // true=Threshold, false=Absolute [cite: 47]
bool isEnergySaving = false;  // Power Mode [cite: 50]

// Measurement Variables
float temperature = 0.0;
float humidity = 0.0;
float currentThreshold = 0.0;
unsigned long lastSensorRead = 0;
const long READ_INTERVAL = 2000; // Read sensor every 2 seconds

// Debounce Configuration [cite: 43]
struct Button {
  const uint8_t PIN;
  bool pressed;
  bool lastState;
  unsigned long lastDebounceTime;
};
const unsigned long DEBOUNCE_DELAY = 50;

Button btnMode = {BTN_MODE_PIN, false, HIGH, 0};
Button btnLed = {BTN_LED_PIN, false, HIGH, 0};
Button btnPower = {BTN_POWER_PIN, false, HIGH, 0};

// ------------------- Helper Functions -------------------

// 1. Button Reading with Debounce
bool readButton(Button &btn) {
  int reading = digitalRead(btn.PIN);
  bool pressConfirmed = false;

  if (reading != btn.lastState) {
    btn.lastDebounceTime = millis();
  }

  if ((millis() - btn.lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading == LOW && !btn.pressed) { // INPUT_PULLUP logic
      btn.pressed = true;
      pressConfirmed = true;
    } else if (reading == HIGH && btn.pressed) {
      btn.pressed = false;
    }
  }
  btn.lastState = reading;
  return pressConfirmed;
}

// 2. Set LEDs Helper
void setLeds(int count) {
  digitalWrite(LED1_PIN, count >= 1 ? HIGH : LOW);
  digitalWrite(LED2_PIN, count >= 2 ? HIGH : LOW);
  digitalWrite(LED3_PIN, count >= 3 ? HIGH : LOW);
  digitalWrite(LED4_PIN, count >= 4 ? HIGH : LOW);
  digitalWrite(LED5_PIN, count >= 5 ? HIGH : LOW);
}

void turnOffLeds() {
  setLeds(0);
}

// 3. Update BarGraph Logic [cite: 53-65]
void updateBarGraph() {
  if (!systemOn) {
    turnOffLeds();
    return;
  }

  float value = isTempMode ? temperature : humidity;
  int ledsToLight = 0;

  if (isThresholdMode) {
    // --- Threshold Mode ---
    float diff = value - currentThreshold;
    // Defining boundaries (You can adjust these values for the report)
    if (diff < -5.0) ledsToLight = 1;         // Far below
    else if (diff < -2.0) ledsToLight = 2;    // Below
    else if (abs(diff) <= 2.0) ledsToLight = 3; // Near (Target)
    else if (diff > 5.0) ledsToLight = 5;     // Much above
    else ledsToLight = 4;                     // Above
  } else {
    // --- Absolute Mode ---
    if (isTempMode) {
      // Temp Range example: 20-40 C
      if (value < 24) ledsToLight = 1;
      else if (value < 28) ledsToLight = 2;
      else if (value < 32) ledsToLight = 3;
      else if (value < 36) ledsToLight = 4;
      else ledsToLight = 5;
    } else {
      // Humid Range example: 30-80 %
      if (value < 40) ledsToLight = 1;
      else if (value < 50) ledsToLight = 2;
      else if (value < 60) ledsToLight = 3;
      else if (value < 70) ledsToLight = 4;
      else ledsToLight = 5;
    }
  }
  setLeds(ledsToLight);
}

// 4. Sleep Logic [cite: 66-74]
void enterLightSleep() {
  Serial.println(">> ZZZ... Entering Light Sleep for 10 seconds...");
  Serial.flush(); // Ensure message is sent before sleep
  
  turnOffLeds(); // Optional: Save more power by turning off LEDs during sleep
  
  // Configure wakeup timer (10 seconds * 1,000,000 microseconds)
  esp_sleep_enable_timer_wakeup(10 * 1000000);
  
  // Enter light sleep
  esp_light_sleep_start();
  
  // Code resumes here after wakeup
  Serial.println(">> WAKE UP! Resuming operation...");
}

// 5. Serial Status Report [cite: 90-100]
void printStatus() {
  Serial.println("\n===== Smart Environment Monitor =====");
  Serial.print("Measurement : "); Serial.println(isTempMode ? "TEMP" : "HUMID");
  Serial.print("LED Mode    : "); Serial.println(isThresholdMode ? "THRESHOLD" : "ABSOLUTE");
  Serial.print("Power Mode  : "); Serial.println(isEnergySaving ? "ENERGY_SAVING" : "NORMAL");
  Serial.print("System State: "); Serial.println(systemOn ? "ON" : "OFF");
  Serial.print("Temperature : "); Serial.print(temperature); Serial.println(" C");
  Serial.print("Humidity    : "); Serial.print(humidity); Serial.println(" %");
  Serial.print("Threshold   : "); Serial.println(currentThreshold);
  Serial.println("=====================================");
}

// ------------------- Main Setup -------------------
void setup() {
  Serial.begin(115200);
  dht.begin();

  pinMode(LED1_PIN, OUTPUT);
  pinMode(LED2_PIN, OUTPUT);
  pinMode(LED3_PIN, OUTPUT);
  pinMode(LED4_PIN, OUTPUT);
  pinMode(LED5_PIN, OUTPUT);

  pinMode(BTN_MODE_PIN, INPUT_PULLUP);
  pinMode(BTN_LED_PIN, INPUT_PULLUP);
  pinMode(BTN_POWER_PIN, INPUT_PULLUP);
  
  pinMode(POT_PIN, INPUT);

  Serial.println("System Initialized.");
}

// ------------------- Main Loop -------------------
void loop() {
  // 1. Handle Serial Commands [cite: 75]
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim(); 
    cmd.toUpperCase();

    if (cmd == "ON") systemOn = true;
    else if (cmd == "OFF") { systemOn = false; turnOffLeds(); }
    else if (cmd == "MODE TEMP") isTempMode = true;
    else if (cmd == "MODE HUM") isTempMode = false;
    else if (cmd == "SLEEP") enterLightSleep();
    
    // Force a status print after command
    if(systemOn) printStatus();
  }

  // 2. Read Buttons
  if (readButton(btnMode)) {
    isTempMode = !isTempMode;
    Serial.println(">> Button: Mode Toggled");
  }
  if (readButton(btnLed)) {
    isThresholdMode = !isThresholdMode;
    Serial.println(">> Button: LED Mode Toggled");
  }
  if (readButton(btnPower)) {
    isEnergySaving = !isEnergySaving;
    Serial.print(">> Button: Power Mode is now ");
    Serial.println(isEnergySaving ? "ENERGY SAVING" : "NORMAL");
  }

  // 3. System Logic (Only if ON)
  if (systemOn) {
    // A. Read Sensor Periodically
    if (millis() - lastSensorRead > READ_INTERVAL) {
      float t = dht.readTemperature();
      float h = dht.readHumidity();

      // Check if reading is valid [cite: 34]
      if (!isnan(t) && !isnan(h)) {
        temperature = t;
        humidity = h;
      } else {
        Serial.println("Failed to read from DHT sensor!");
      }
      
      // Print Status periodically
      printStatus(); 
      lastSensorRead = millis();
      
      // Handle Energy Saving Sleep Logic [cite: 66-67]
      // If in energy saving mode, sleep after update
      if (isEnergySaving) {
         updateBarGraph(); // Update LEDs before sleeping so user sees state
         delay(100);       // Brief delay to allow LED update
         enterLightSleep();
      }
    }

    // B. Read Potentiometer & Map Threshold [cite: 36-40]
    int potValue = analogRead(POT_PIN);
    if (isTempMode) {
      currentThreshold = map(potValue, 0, 4095, 20, 35); // 20-35 C
    } else {
      currentThreshold = map(potValue, 0, 4095, 30, 80); // 30-80 %
    }

    // C. Update Display
    updateBarGraph();
  }
  
  // Small delay for stability
  delay(50); 
}