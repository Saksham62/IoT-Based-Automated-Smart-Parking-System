// Blynk defines MUST be before includes
#define BLYNK_TEMPLATE_ID   "TMPL3yFi8IKyd"
#define BLYNK_TEMPLATE_NAME "Smart Parking System"
#define BLYNK_AUTH_TOKEN    "y-Oc5xc_PxEZwlVEyia55i-cEgBBYaJj"
#define BLYNK_PRINT Serial

#include <Wire.h>
#include <SPI.h>
#include <MFRC522.h>
#include "RTClib.h"
#include <ESP32Servo.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>
#include <ThingSpeak.h>
#include <BlynkSimpleEsp32.h>

// ── WiFi ────────────────────────────────────────────────
#define WIFI_SSID     "Saksham"
#define WIFI_PASSWORD "saksham62"

// ── ThingSpeak ──────────────────────────────────────────
#define TS_CHANNEL_ID  3422970
#define TS_WRITE_KEY   "GB0V1A7AXYV5ZE0P"
WiFiClient tsClient;

// ── IR Sensors ──────────────────────────────────────────
#define IR1 14  
#define IR2 4
#define IR3 17
#define IR4 16
int irPins[4] = {IR1, IR2, IR3, IR4};

bool slotStatus[4];       
bool prevSlotStatus[4];   
bool slotAuthorised[4];   
int  occupiedCount = 0;
#define TOTAL_SLOTS 4

#define IR_OCCUPIED_STATE LOW  

// ── Peripherals (Buzzer moved to 12 — Safe as an Output) ──
#define BUZZER    12  
#define LED_GREEN 32
#define LED_RED   33

// ── RC522 ───────────────────────────────────────────────
#define SS_ENTRY 5
#define SS_EXIT  13
#define RST_PIN  27
MFRC522 rfidEntry(SS_ENTRY, RST_PIN);
MFRC522 rfidExit(SS_EXIT,  RST_PIN);

#define CONSTANT_BALANCE 100

// ── RTC ─────────────────────────────────────────────────
RTC_DS3231 rtc;

// ── Servos ──────────────────────────────────────────────
Servo entryServo;
Servo exitServo;
#define SERVO_ENTRY_PIN  25
#define SERVO_EXIT_PIN   26
#define BARRIER_CLOSED    0
#define BARRIER_OPEN     90
#define BARRIER_DURATION 4000

bool entryBarrierOpen    = false;
bool exitBarrierOpen     = false;
unsigned long entryBarrierTimer = 0;
unsigned long exitBarrierTimer  = 0;

// ── OLED ────────────────────────────────────────────────
#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT  64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

#define OLED_TIMEOUT 4000
unsigned long oledTimer       = 0;
bool          oledShowingTemp = false;

bool          buzzerActive = false;
unsigned long buzzerTimer  = 0;
#define BUZZER_DURATION 3000

// ── Auth UIDs ───────────────────────────────────────────
String authorisedUIDs[] = {"6A 64 26 07", "0D 52 FE 06"};
int totalAuthorised = 2;

// ── Entry log ───────────────────────────────────────────
struct EntryRecord {
  String   uid;
  DateTime time;
  bool     active;
  int      assignedSlot;
};
EntryRecord entries[10];
int entryCount = 0;

float ratePerHour = 20.0;

bool          expectingEntry      = false;
unsigned long expectingEntryTimer = 0;
#define ENTRY_WINDOW 10000

float  dailyIncome  = 0.0;
int    vehiclesToday = 0;
String todayDate     = "";

unsigned long lastThingSpeak  = 0;
unsigned long lastBlynkUpdate = 0;
#define TS_INTERVAL      16000
#define BLYNK_INTERVAL    2000

String lastEntryUID = "None";
String lastExitFee  = "None";

bool systemReady = false;
#define STARTUP_DELAY 2000  

void openEntryBarrier();
void openExitBarrier();
void showOLEDWelcome();

// ─────────────────────────────────────────────────────────
// BLYNK CALLBACKS
// ─────────────────────────────────────────────────────────
BLYNK_CONNECTED() {
  Blynk.syncAll();
}

BLYNK_WRITE(V8) {
  if (param.asInt() == 1) {
    openEntryBarrier();
    Blynk.virtualWrite(V8, 0);
  }
}

BLYNK_WRITE(V9) {
  if (param.asInt() == 1) {
    openExitBarrier();
    Blynk.virtualWrite(V9, 0);
  }
}

// ─────────────────────────────────────────────────────────
// WIFI
// ─────────────────────────────────────────────────────────
void connectWiFi() {
  Serial.print("Connecting WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 20) {
    delay(500); Serial.print("."); tries++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi OK — " + WiFi.localIP().toString());
  } else {
    Serial.println("\nWiFi failed — offline mode");
  }
}

// ─────────────────────────────────────────────────────────
// BARRIERS
// ─────────────────────────────────────────────────────────
void openEntryBarrier() {
  entryServo.write(BARRIER_OPEN);
  entryBarrierOpen  = true;
  entryBarrierTimer = millis();
}

void openExitBarrier() {
  exitServo.write(BARRIER_OPEN);
  exitBarrierOpen  = true;
  exitBarrierTimer = millis();
}

void handleBarriers() {
  if (entryBarrierOpen && millis() - entryBarrierTimer >= BARRIER_DURATION) {
    entryServo.write(BARRIER_CLOSED);
    entryBarrierOpen = false;
  }
  if (exitBarrierOpen && millis() - exitBarrierTimer >= BARRIER_DURATION) {
    exitServo.write(BARRIER_CLOSED);
    exitBarrierOpen = false;
  }
}

// ─────────────────────────────────────────────────────────
// BUZZER & LED HANDLERS
// ─────────────────────────────────────────────────────────
void startBuzzer() {
  if (!buzzerActive) {
    digitalWrite(BUZZER, HIGH);
    buzzerActive = true;
    buzzerTimer  = millis();
  }
}

void handleBuzzer() {
  if (buzzerActive && millis() - buzzerTimer >= BUZZER_DURATION) {
    digitalWrite(BUZZER, LOW);
    buzzerActive = false;
  }
}

void shortBeep() {
  digitalWrite(BUZZER, HIGH);
  digitalWrite(LED_GREEN, HIGH);
  delay(200);
  digitalWrite(BUZZER, LOW);
  digitalWrite(LED_GREEN, LOW);
}

void deniedBeep() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(BUZZER, HIGH);
    digitalWrite(LED_RED, HIGH); 
    delay(80);
    digitalWrite(BUZZER, LOW);  
    digitalWrite(LED_RED, LOW);  
    delay(80);
  }
}

void handleAlertLEDs() {
  // If parking is full or an unauthorized alert is active, turn on the Red LED
  if (isParkingFull() || buzzerActive) {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_GREEN, LOW);
  } else {
    digitalWrite(LED_RED, LOW);
    // If there are open slots, you can leave Green resting or low
  }
}

// ─────────────────────────────────────────────────────────
// OLED SCREENS
// ─────────────────────────────────────────────────────────
int countAvailable() {
  int count = 0;
  for (int i = 0; i < 4; i++) if (!slotStatus[i]) count++;
  return count;
}

void showOLEDWelcome() {
  int available = countAvailable();
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);

  display.setCursor(22, 0);
  display.println("PARKING SYSTEM");
  display.drawLine(0, 10, 128, 10, WHITE);

  display.setCursor(0, 15);
  display.print("S1: "); display.print(slotStatus[0] ? "OCC" : "FRE");
  display.print("   S2: "); display.println(slotStatus[1] ? "OCC" : "FRE");

  display.setCursor(0, 27);
  display.print("S3: "); display.print(slotStatus[2] ? "OCC" : "FRE");
  display.print("   S4: "); display.println(slotStatus[3] ? "OCC" : "FRE");

  display.drawLine(0, 39, 128, 39, WHITE);

  display.setCursor(0, 45);
  display.print("Available Slots: ");
  display.print(available);

  display.setCursor(0, 56);
  if (available == 0) {
    display.println("*** PARKING FULL ***");
  } else {
    display.println("Scan RFID Card...");
  }

  display.display();
  oledShowingTemp = false;
}

void showOLEDEntryGranted(int balance) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(20, 0);  display.println("ACCESS GRANTED");
  display.drawLine(0, 10, 128, 10, WHITE);
  display.setCursor(0, 18);  display.println("Welcome!");
  display.setCursor(0, 32);
  display.print("Prototype Bal: Rs "); display.println(balance);
  display.drawLine(0, 46, 128, 46, WHITE);
  display.setCursor(0, 52);  display.println("Gate Opening...");
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDExitSummary(DateTime entry, DateTime exitDT, float fee, int newBal) {
  int hrs  = (exitDT.unixtime() - entry.unixtime()) / 3600;
  int mins = ((exitDT.unixtime() - entry.unixtime()) % 3600) / 60;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(25, 0);  display.println("EXIT SUMMARY");
  display.drawLine(0, 10, 128, 10, WHITE);
  display.setCursor(0, 15);
  display.print("Time inside: "); display.print(hrs); display.print("h "); display.print(mins); display.println("m");
  display.setCursor(0, 28);
  display.print("Rate: Rs "); display.print(fee, 0);
  display.setCursor(0, 40);
  display.print("Remaining: Rs "); display.println(newBal);
  display.drawLine(0, 52, 128, 52, WHITE);
  display.setCursor(0, 56);  display.println("Safe Journey!");
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDFull() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(22, 10);  display.println("ACCESS DENIED");
  display.drawLine(0, 22, 128, 22, WHITE);
  display.setCursor(25, 38);  display.println("PARKING FULL");
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDDenied(String reason) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(22, 10);  display.println("ACCESS DENIED");
  display.drawLine(0, 22, 128, 22, WHITE);
  display.setCursor(15, 38);  display.println(reason);
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDAlert(int slotNum) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(30, 0);  display.println("!! ALERT !!");
  display.drawLine(0, 10, 128, 10, WHITE);
  display.setCursor(10, 24); display.println("Unauthorized Car");
  display.setCursor(10, 42); display.print("In Slot: "); display.println(slotNum);
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDMultipleSlots() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(30, 0);  display.println("!! ALERT !!");
  display.drawLine(0, 10, 128, 10, WHITE);
  display.setCursor(10, 24); display.println("Multiple Slots");
  display.setCursor(10, 42); display.println("Triggered!");
  display.display();
  oledShowingTemp = true;
  oledTimer = millis();
}

void showOLEDBooting() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  display.setCursor(20, 20); display.println("SMART PARKING");
  display.setCursor(25, 38); display.println("Starting up...");
  display.display();
}

void handleOLEDTimeout() {
  if (oledShowingTemp && millis() - oledTimer >= OLED_TIMEOUT) {
    showOLEDWelcome();
  }
}

// ─────────────────────────────────────────────────────────
// HELPERS
// ─────────────────────────────────────────────────────────
String getUID(MFRC522 &reader) {
  String uid = "";
  for (byte i = 0; i < reader.uid.size; i++) {
    if (reader.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(reader.uid.uidByte[i], HEX);
    if (i < reader.uid.size - 1) uid += " ";
  }
  uid.toUpperCase();
  return uid;
}

bool isAuthorised(String uid) {
  for (int i = 0; i < totalAuthorised; i++) {
    if (uid == authorisedUIDs[i]) return true;
  }
  return false;
}

int findEntry(String uid) {
  for (int i = 0; i < entryCount; i++) {
    if (entries[i].uid == uid && entries[i].active) return i;
  }
  return -1;
}

void logEntry(String uid, DateTime t) {
  if (entryCount >= 10) entryCount = 0; 
  entries[entryCount].uid          = uid;
  entries[entryCount].time         = t;
  entries[entryCount].active       = true;
  entries[entryCount].assignedSlot = -1;
  entryCount++;
  lastEntryUID = uid;
  vehiclesToday++;
}

float calcFee(DateTime entry, DateTime exitT) {
  long secs = exitT.unixtime() - entry.unixtime();
  if (secs < 0) secs = 0;
  float hrs = secs / 3600.0;
  if (hrs < 1.0) hrs = 1.0; 
  return ceil(hrs * 2) / 2.0 * ratePerHour;
}

bool isParkingFull() {
  return occupiedCount >= TOTAL_SLOTS;
}

void checkDailyReset() {
  DateTime now = rtc.now();
  String today = String(now.year()) + "-" + String(now.month()) + "-" + String(now.day());
  if (today != todayDate) {
    dailyIncome   = 0.0;
    vehiclesToday = 0;
    todayDate     = today;
  }
}

// ─────────────────────────────────────────────────────────
// IR SENSOR MANAGEMENT
// ─────────────────────────────────────────────────────────
void readSlots() {
  occupiedCount = 0;
  for (int i = 0; i < 4; i++) {
    slotStatus[i] = (digitalRead(irPins[i]) == IR_OCCUPIED_STATE);
    if (slotStatus[i]) occupiedCount++;
  }
}

void checkSlotChanges() {
  if (!systemReady) return; 

  bool stateChanged = false;

  for (int i = 0; i < 4; i++) {
    // Transition: Empty -> Occupied
    if (slotStatus[i] && !prevSlotStatus[i]) {
      Serial.println("Slot " + String(i+1) + " status: OCCUPIED");
      stateChanged = true;

      if (expectingEntry) {
        int newOccupied = 0;
        for (int j = 0; j < 4; j++) {
          if (slotStatus[j] && !prevSlotStatus[j]) newOccupied++;
        }

        if (newOccupied > 1) {
          showOLEDMultipleSlots();
          startBuzzer();
          Blynk.logEvent("parking_alert", "Multiple slots occupied simultaneously!");
        } else {
          int lastIdx = entryCount - 1;
          if (lastIdx >= 0) {
            entries[lastIdx].assignedSlot = i;
            slotAuthorised[i] = true;
          }
        }
        expectingEntry = false;
      } else {
        if (!slotAuthorised[i]) {
          showOLEDAlert(i + 1);
          startBuzzer();
          Blynk.logEvent("parking_alert", "Unauthorized car in Slot " + String(i+1));
        }
      }
    }

    // Transition: Occupied -> Free
    if (!slotStatus[i] && prevSlotStatus[i]) {
      Serial.println("Slot " + String(i+1) + " status: FREE");
      slotAuthorised[i] = false;
      stateChanged = true;
    }

    prevSlotStatus[i] = slotStatus[i];
  }

  if (expectingEntry && millis() - expectingEntryTimer >= ENTRY_WINDOW) {
    expectingEntry = false;
  }

  if (stateChanged) {
    showOLEDWelcome();
  }
}

// ─────────────────────────────────────────────────────────
// CLOUD COMMUNICATIONS
// ─────────────────────────────────────────────────────────
void pushToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastThingSpeak < TS_INTERVAL) return;

  ThingSpeak.setField(1, slotStatus[0] ? 1 : 0);
  ThingSpeak.setField(2, slotStatus[1] ? 1 : 0);
  ThingSpeak.setField(3, slotStatus[2] ? 1 : 0);
  ThingSpeak.setField(4, slotStatus[3] ? 1 : 0);
  ThingSpeak.setField(5, dailyIncome);
  ThingSpeak.setField(6, vehiclesToday);
  
  ThingSpeak.writeFields(TS_CHANNEL_ID, TS_WRITE_KEY);
  lastThingSpeak = millis();
}

void pushToBlynk() {
  if (millis() - lastBlynkUpdate < BLYNK_INTERVAL) return;

  int available = countAvailable();
  for (int i = 0; i < 4; i++) {
    Blynk.virtualWrite(V0 + i, slotStatus[i] ? 255 : 0);
  }
  Blynk.virtualWrite(V4,  available);
  Blynk.virtualWrite(V5,  String("Rs ") + String(dailyIncome, 0));
  Blynk.virtualWrite(V6,  lastEntryUID);
  Blynk.virtualWrite(V7,  lastExitFee);
  Blynk.virtualWrite(V10, vehiclesToday);

  lastBlynkUpdate = millis();
}

// ─────────────────────────────────────────────────────────
// RFID ENTRY
// ─────────────────────────────────────────────────────────
void checkEntryRFID() {
  digitalWrite(SS_EXIT, HIGH);
  digitalWrite(SS_ENTRY, LOW);
  if (!rfidEntry.PICC_IsNewCardPresent()) return;
  if (!rfidEntry.PICC_ReadCardSerial()) return;

  String uid = getUID(rfidEntry);
  DateTime now = rtc.now();

  if (isParkingFull()) {
    showOLEDFull();
    deniedBeep();
    rfidEntry.PICC_HaltA(); rfidEntry.PCD_StopCrypto1();
    return;
  }

  if (!isAuthorised(uid)) {
    showOLEDDenied("Unregistered card");
    deniedBeep();
    rfidEntry.PICC_HaltA(); rfidEntry.PCD_StopCrypto1();
    return;
  }

  if (findEntry(uid) >= 0) {
    showOLEDDenied("Already inside");
    deniedBeep();
    rfidEntry.PICC_HaltA(); rfidEntry.PCD_StopCrypto1();
    return;
  }

  logEntry(uid, now);
  expectingEntry      = true;
  expectingEntryTimer = millis();

  showOLEDEntryGranted(CONSTANT_BALANCE);
  shortBeep();
  openEntryBarrier();

  rfidEntry.PICC_HaltA(); rfidEntry.PCD_StopCrypto1();
}

// ─────────────────────────────────────────────────────────
// RFID EXIT
// ─────────────────────────────────────────────────────────
void checkExitRFID() {
  digitalWrite(SS_ENTRY, HIGH);
  digitalWrite(SS_EXIT, LOW);
  if (!rfidExit.PICC_IsNewCardPresent()) return;
  if (!rfidExit.PICC_ReadCardSerial()) return;

  String uid = getUID(rfidExit);
  DateTime now = rtc.now();

  int idx = findEntry(uid);
  if (idx < 0) {
    showOLEDDenied("No entry record");
    deniedBeep();
    rfidExit.PICC_HaltA(); rfidExit.PCD_StopCrypto1();
    return;
  }

  float fee = calcFee(entries[idx].time, now);
  int newBalance = max(0, (int)(CONSTANT_BALANCE - fee));

  dailyIncome += fee;
  lastExitFee  = "Rs " + String(fee, 0);

  if (entries[idx].assignedSlot >= 0) {
    slotAuthorised[entries[idx].assignedSlot] = false;
  }
  entries[idx].active = false;

  showOLEDExitSummary(entries[idx].time, now, fee, newBalance);
  shortBeep();
  openExitBarrier();

  rfidExit.PICC_HaltA(); rfidExit.PCD_StopCrypto1();
}

// ─────────────────────────────────────────────────────────
// SYSTEM INITIALIZATION
// ─────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Wire.begin();
  SPI.begin();

  pinMode(SS_ENTRY, OUTPUT); digitalWrite(SS_ENTRY, HIGH);
  pinMode(SS_EXIT,  OUTPUT); digitalWrite(SS_EXIT,  HIGH);
  rfidEntry.PCD_Init();
  rfidExit.PCD_Init();

  if (!rtc.begin()) { while (true); }
  DateTime now = rtc.now();
  todayDate = String(now.year()) + "-" + String(now.month()) + "-" + String(now.day());

  entryServo.attach(SERVO_ENTRY_PIN); entryServo.write(BARRIER_CLOSED);
  exitServo.attach(SERVO_EXIT_PIN);   exitServo.write(BARRIER_CLOSED);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { while (true); }

  // Set alert indicators as actual outputs
  pinMode(BUZZER,    OUTPUT); digitalWrite(BUZZER,    LOW);
  pinMode(LED_GREEN, OUTPUT); digitalWrite(LED_GREEN, LOW);
  pinMode(LED_RED,   OUTPUT); digitalWrite(LED_RED,   LOW);

  showOLEDBooting();
  connectWiFi();
  ThingSpeak.begin(tsClient);
  Blynk.begin(BLYNK_AUTH_TOKEN, WIFI_SSID, WIFI_PASSWORD);

  // Initialize all 4 IR pins using true software pull-ups
  for (int i = 0; i < 4; i++) {
    pinMode(irPins[i], INPUT_PULLUP);
  }

  delay(STARTUP_DELAY);

  // Baseline Calibration
  readSlots();
  for (int i = 0; i < 4; i++) {
    prevSlotStatus[i] = slotStatus[i];
    if (slotStatus[i]) slotAuthorised[i] = true;
  }

  systemReady = true;
  shortBeep();
  showOLEDWelcome();
}

// ─────────────────────────────────────────────────────────
// MAIN LOOP
// ─────────────────────────────────────────────────────────
void loop() {
  Blynk.run();
  handleBarriers();
  handleBuzzer();
  handleOLEDTimeout();
  handleAlertLEDs();

  readSlots();
  checkSlotChanges();
  checkDailyReset();
  checkEntryRFID();
  checkExitRFID();
  pushToThingSpeak();
  pushToBlynk();
}