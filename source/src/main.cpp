#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h> 
#include <TinyGPS++.h>
#include <DHT.h>

// --- Definitions ---
#define i2c_Address 0x3c 
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1 
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const int MPU_ADDR = 0x68;
TinyGPSPlus gps;

// DHT11 Sensor Setup
#define DHTPIN 15      
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);
float currentTemp = 0.0;
float currentHum = 0.0;

// Hardware Serial Ports
HardwareSerial SerialGSM(1); 
HardwareSerial SerialGPS(2); 

// Pins Mapping
const int GSM_RX_PIN = 27; 
const int GSM_TX_PIN = 26; 
const int GPS_RX_PIN = 16; 
const int GPS_TX_PIN = 17; 
const int HEART_BEAT_PIN = 34;

constexpr char EMERGENCY_NUM[] = "";  // Add a lab test recipient in a private copy only.


// --- Variables (Health) ---
unsigned long lastBeatTime = 0;
int currentBPM = 0;
bool pulseDetected = false;
const int UPPER_THRESHOLD = 2300; 
const int LOWER_THRESHOLD = 2000; 
int signalMax = 0;
int signalMin = 4095;
unsigned long lastAmplitudeCheck = 0;
bool fingerAttached = false;

// --- 5-PHASE WRIST FALL ALGORITHM VARIABLES ---
#define FREE_FALL_THRESHOLD 0.4     // g
#define IMPACT_THRESHOLD 2.5        // g 
#define WRIST_INACTIVITY_LIMIT 30.0 // deg/s 
#define FREE_FALL_WINDOW 1500       // ms 
#define CONFIRM_WAIT_TIME 5000      // ms 
#define COOLDOWN_TIME 60000         // ms 

float accelX, accelY, accelZ, accelMag;
float gyroX, gyroY, gyroZ, gyroMag;

enum State {
  STATE_IDLE,
  STATE_FREE_FALL,
  STATE_IMPACT,
  STATE_CONFIRMING,
  STATE_ALERTING,
  STATE_COOLDOWN
};
State fallState = STATE_IDLE;

unsigned long freeFallTime = 0;
unsigned long impactTime = 0;
unsigned long confirmStartTime = 0;
unsigned long cooldownStartTime = 0;
bool showFallOnOled = false;

// --- Status Flags ---
bool oledOk = false;
bool mpuOk = false;
bool gsmOk = false;
bool dhtOk = false;

// ==========================================
// GSM HELPER FUNCTIONS
// ==========================================
void flushGSM() {
  while (SerialGSM.available()) SerialGSM.read();
}

String readGSMResponse(unsigned long timeout) {
  String resp = "";
  unsigned long start = millis();
  while (millis() - start < timeout) {
    while (SerialGSM.available()) {
      resp += (char)SerialGSM.read();
    }
    if (resp.indexOf("OK") >= 0 || resp.indexOf("ERROR") >= 0 || resp.indexOf(">") >= 0) {
      delay(100); 
      while (SerialGSM.available()) resp += (char)SerialGSM.read();
      break;
    }
    delay(10);
  }
  return resp;
}

bool sendATCommand(const char *cmd, const char *expected, unsigned long timeout) {
  flushGSM();
  SerialGSM.println(cmd);
  String resp = readGSMResponse(timeout);
  return (resp.indexOf(expected) >= 0);
}

bool sendEmergencySMS() {
  if (EMERGENCY_NUM[0] == '\0') {
    Serial.println("Bench demo: no SMS test recipient configured.");
    return false;
  }
  Serial.println("[GSM] Waking up module...");
  sendATCommand("AT", "OK", 1000); 
  delay(200);
  sendATCommand("AT", "OK", 1000); 

  if (!sendATCommand("AT", "OK", 3000)) {
    Serial.println("[GSM FAIL] Module is dead or disconnected!");
    return false;
  }
  
  Serial.println("[GSM] Preparing Emergency SMS...");
  if (!sendATCommand("AT+CMGF=1", "OK", 2000)) return false;
  
  flushGSM();
  SerialGSM.print("AT+CMGS=\"");
  SerialGSM.print(EMERGENCY_NUM);
  SerialGSM.println("\"");
  
  String prompt = readGSMResponse(5000);
  if (prompt.indexOf(">") < 0) {
    SerialGSM.write(27); // ESC to cancel
    return false;
  }
  
  SerialGSM.print("EMERGENCY! Fall detected. Wrist is motionless. Check on the person!");
  delay(100);
  SerialGSM.write(26); // Send CTRL+Z
  
  Serial.println("[GSM] Sending over network, waiting for confirmation...");
  String resp = readGSMResponse(15000);
  delay(2000);
  sendATCommand("AT", "OK", 2000); 
  
  return (resp.indexOf("+CMGS:") >= 0);
}

// ==========================================
// SETUP
// ==========================================
void setup() {
  Serial.begin(115200);
  delay(1000); 
  Serial.println("\n--- Wrist System Booting ---");

  SerialGSM.begin(9600, SERIAL_8N1, GSM_RX_PIN, GSM_TX_PIN);
  SerialGPS.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Wire.begin(21, 22, 100000); 
  dht.begin();


  if(!display.begin(i2c_Address, true)) { 
    oledOk = false;
  } else {
    oledOk = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    display.setCursor(0,0);
    display.println("Booting System...");
    display.display();
  }

  // --- RAW MPU6050 INITIALIZATION ---
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);  
  Wire.write(0x00);  
  if (Wire.endTransmission(true) == 0) {
    mpuOk = true;
    Wire.beginTransmission(MPU_ADDR); Wire.write(0x1C); Wire.write(0x10); Wire.endTransmission(true);
    Wire.beginTransmission(MPU_ADDR); Wire.write(0x1B); Wire.write(0x08); Wire.endTransmission(true);
    Wire.beginTransmission(MPU_ADDR); Wire.write(0x1A); Wire.write(0x03); Wire.endTransmission(true);
    Serial.println("[OK] MPU6050 Configured.");
  } else {
    mpuOk = false;
    Serial.println("[FAIL] MPU6050 not found.");
  }

  if (sendATCommand("AT", "OK", 2000)) gsmOk = true; else gsmOk = false;
  pinMode(HEART_BEAT_PIN, INPUT);
  Serial.println("--- Boot Sequence Complete ---\n");
}

// ==========================================
// MAIN LOOP
// ==========================================
void loop() {
  unsigned long currentMillis = millis();

  // --- 1. Heart Rate processing ---
  int heartValue = analogRead(HEART_BEAT_PIN);
  if (heartValue > signalMax) signalMax = heartValue;
  if (heartValue < signalMin) signalMin = heartValue;

  if (currentMillis - lastAmplitudeCheck > 2000) {
    if ((signalMax - signalMin) < 150) { fingerAttached = false; currentBPM = 0; }
    else fingerAttached = true;
    signalMax = 0; signalMin = 4095; lastAmplitudeCheck = currentMillis;
  }
  
  if (fingerAttached) {
    if (heartValue > UPPER_THRESHOLD && !pulseDetected) {
      pulseDetected = true;
      unsigned long beatInterval = currentMillis - lastBeatTime;
      lastBeatTime = currentMillis;
      if (beatInterval > 300 && beatInterval < 2000) currentBPM = constrain((60000 / beatInterval), 1, 180);
    }
    if (heartValue < LOWER_THRESHOLD) pulseDetected = false; 
  } else currentBPM = 0;
  
  // --- 2. GPS & DHT ---
  while (SerialGPS.available() > 0) gps.encode(SerialGPS.read());

  static unsigned long lastDhtRead = 0;
  if (currentMillis - lastDhtRead > 2000) {
    lastDhtRead = currentMillis;
    float t = dht.readTemperature();
    if (!isnan(t)) { dhtOk = true; currentTemp = t; } else dhtOk = false;
  }
  
  // --- 3. MPU6050 Data Read ---
  if (mpuOk) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADDR, 14, true);

    int16_t rawAcX = Wire.read() << 8 | Wire.read();
    int16_t rawAcY = Wire.read() << 8 | Wire.read();
    int16_t rawAcZ = Wire.read() << 8 | Wire.read();
    Wire.read() << 8 | Wire.read(); // skip temp
    int16_t rawGyX = Wire.read() << 8 | Wire.read();
    int16_t rawGyY = Wire.read() << 8 | Wire.read();
    int16_t rawGyZ = Wire.read() << 8 | Wire.read();
    
    accelX = rawAcX / 4096.0; accelY = rawAcY / 4096.0; accelZ = rawAcZ / 4096.0;
    accelMag = sqrt(accelX*accelX + accelY*accelY + accelZ*accelZ);
    
    gyroX = rawGyX / 65.5; gyroY = rawGyY / 65.5; gyroZ = rawGyZ / 65.5;
    gyroMag = sqrt(gyroX*gyroX + gyroY*gyroY + gyroZ*gyroZ);

    // --- 4. 5-PHASE WRIST STATE MACHINE ---
    switch (fallState) {
      case STATE_IDLE:
        if (accelMag < FREE_FALL_THRESHOLD) { fallState = STATE_FREE_FALL; freeFallTime = currentMillis; } 
        else if (accelMag > IMPACT_THRESHOLD) { fallState = STATE_IMPACT; impactTime = currentMillis; }
        break;
      case STATE_FREE_FALL:
        if (currentMillis - freeFallTime > FREE_FALL_WINDOW) fallState = STATE_IDLE; 
        if (accelMag > IMPACT_THRESHOLD) { fallState = STATE_IMPACT; impactTime = currentMillis; }
        break;
      case STATE_IMPACT:
        if (currentMillis - impactTime > 300) { fallState = STATE_CONFIRMING; confirmStartTime = currentMillis; }
        break;
      case STATE_CONFIRMING:
        if (gyroMag > WRIST_INACTIVITY_LIMIT) fallState = STATE_IDLE; 
        else if (currentMillis - confirmStartTime >= CONFIRM_WAIT_TIME) fallState = STATE_ALERTING;
        break;
      case STATE_ALERTING:
        showFallOnOled = true;
        if (gsmOk) sendEmergencySMS();
        fallState = STATE_COOLDOWN;
        cooldownStartTime = millis();
        break;
      case STATE_COOLDOWN:
        showFallOnOled = false;
        if (currentMillis - cooldownStartTime >= COOLDOWN_TIME) fallState = STATE_IDLE; 
        break;
    }
  }


  // --- 6. Serial Monitor Print ---
  static unsigned long lastPrint = 0;
  if(currentMillis - lastPrint > 2000) { 
    lastPrint = currentMillis;
    
    Serial.println("\nBPM\t| TEMP\t| G-FORCE | GYRO\t| FALL STATE\t| GPS\t\t| GSM");
    Serial.println("--------------------------------------------------------------------------------------");
    
    if (currentBPM > 0) Serial.print(currentBPM); else Serial.print("0"); Serial.print("\t| ");
    if (dhtOk) Serial.print(currentTemp, 1); else Serial.print("FAIL"); Serial.print("\t| ");
    
    if (mpuOk) {
      Serial.print(accelMag, 2); Serial.print("g | ");
      Serial.print(gyroMag, 0); Serial.print(" d/s\t| ");
      switch (fallState) {
        case STATE_IDLE: Serial.print("IDLE"); break;
        case STATE_FREE_FALL: Serial.print("DROPPING"); break;
        case STATE_IMPACT: Serial.print("IMPACT"); break;
        case STATE_CONFIRMING: Serial.print("CHECKING"); break;
        case STATE_ALERTING: Serial.print("ALERT!"); break;
        case STATE_COOLDOWN: Serial.print("COOLDOWN"); break;
      }
    } else Serial.print("FAIL\t| FAIL\t| ERROR");
    Serial.print("\t| ");
    
    if (gps.location.isValid()) {
      Serial.print("GPS fix available");
    } else Serial.print("WAITING");
    Serial.print("\t| ");
    
    Serial.println(gsmOk ? "OK" : "FAIL");
    Serial.println("--------------------------------------------------------------------------------------");

    // --- 7. OLED Updates ---
    if (oledOk) {
      display.clearDisplay();
      display.setCursor(0,0);
      
      if (showFallOnOled) {
        display.setTextSize(2); 
        display.setCursor(0, 20);
        display.println("FALL");
        display.println("DETECTED!");
        display.setTextSize(1); 
      } else {
        display.println("--- smart watch ---");
        display.println("");
        display.print("BPM : ");
        if (currentBPM > 0) display.println(currentBPM); else display.println("0");

        if (dhtOk) {
          if (currentTemp > 40.0) display.println("Fever Expected!");
          else { display.print("Temp: "); display.print(currentTemp, 1); display.println(" C"); }
        } else display.println("Temp: Error");
        
        display.println("");
        display.print("GPS : ");
        display.println(gps.location.isValid() ? "Fix OK" : "Searching...");
      }
      display.display();
    }
  }
}
