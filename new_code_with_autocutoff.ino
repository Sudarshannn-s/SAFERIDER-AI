#include <WiFi.h>
#include <ThingSpeak.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <OneWire.h>
#include <DallasTemperature.h>

/* -------- WIFI & CLOUD CONFIG -------- */
#define WIFI_SSID "IOT@12345"
#define WIFI_PASS "IOT@12345"
#define CHANNEL_ID 3215937
#define WRITE_API_KEY "YYMHK9E4C0XHAS9X"

/* -------- PIN DEFINITIONS -------- */
#define MQ2_PIN        34
#define BUZZER_PIN     27
#define RELAY_PIN      5
#define FAN_PIN        4
#define ONE_WIRE_BUS   25

/* -------- THRESHOLDS -------- */
#define GAS_THRESHOLD        3700

#define TEMP_LOW_LIMIT       30.0
#define TEMP_MEDIUM_LIMIT    45.0
#define TEMP_HIGH_LIMIT      60.0

#define TEMP_RATE_THRESHOLD  0.3
#define TEMP_RISE_TIME       9000

/* -------- OBJECT CREATION -------- */
LiquidCrystal_I2C lcd(0x27, 16, 2);
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
WiFiClient client;

/* -------- VARIABLES -------- */
float prevTemp = 0;
unsigned long prevTime = 0;
unsigned long tempRiseStart = 0;

unsigned long lcdTimer = 0;
int lcdPage = 0;

int relayState = 1;

/* -------- FAN AUTO CUTOFF VARIABLES -------- */
unsigned long fanStartTime = 0;
bool fanOn = false;
bool fanLock = false;
int fanSec = 0;

/* -------- THINGSPEAK FUNCTION -------- */
void sendThingSpeak(float temp, int gas, int relay) {
  int coValue = gas;
  int smokeValue = gas * 0.6;
  ThingSpeak.setField(1, temp);
  ThingSpeak.setField(2, coValue);
  ThingSpeak.setField(3, smokeValue);
  ThingSpeak.setField(4, relay);
  ThingSpeak.writeFields(CHANNEL_ID, WRITE_API_KEY);
}

void setup() {
  Serial.begin(9600);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, HIGH);

  lcd.init();
  lcd.backlight();

  sensors.begin();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lcd.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }

  ThingSpeak.begin(client);

  lcd.clear();
  lcd.print("System Ready");
  delay(1500);

  prevTime = millis();
}

void loop() {

  /* -------- SENSOR READINGS -------- */
  int gasValue = analogRead(MQ2_PIN);

  sensors.requestTemperatures();
  float currentTemp = sensors.getTempCByIndex(0);

  unsigned long now = millis();
  float timeDiff = (now - prevTime) / 1000.0;
  float tempRate = (currentTemp - prevTemp) / timeDiff;

  String tempLevel = "LOW";

  /* ---------- GAS DETECTION ---------- */
  if (gasValue >= GAS_THRESHOLD) {
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(RELAY_PIN, LOW);
    digitalWrite(FAN_PIN, HIGH);
    fanStartTime = millis();
    fanOn = true;
    fanLock = true;
    relayState = 0;

    lcd.clear();
    lcd.print("GAS DETECTED");

    sendThingSpeak(currentTemp, gasValue, relayState);
    delay(2000);
    return;
  }

  /* ---------- THERMAL RUNAWAY ---------- */
  if (tempRate > TEMP_RATE_THRESHOLD) {
    if (tempRiseStart == 0) tempRiseStart = millis();

    if (millis() - tempRiseStart >= TEMP_RISE_TIME) {
      digitalWrite(RELAY_PIN, LOW);
      digitalWrite(FAN_PIN, HIGH);
      fanStartTime = millis();
      fanOn = true;
      fanLock = true;
      digitalWrite(BUZZER_PIN, HIGH);
      relayState = 0;

      lcd.clear();
      lcd.print("THERMAL RUNAWAY");
      lcd.setCursor(0,1);
      lcd.print("RELAY OFF");

      sendThingSpeak(currentTemp, gasValue, relayState);
      delay(2000);
      return;
    }
  } else {
    tempRiseStart = 0;
  }

  /* ---------- TEMP LEVEL CONTROL ---------- */
  if (currentTemp < TEMP_LOW_LIMIT) {
    tempLevel = "SAFE";
    if (!fanLock) digitalWrite(FAN_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
  }
  else if (currentTemp >= TEMP_LOW_LIMIT && currentTemp < TEMP_MEDIUM_LIMIT) {
    tempLevel = "RISKY";
    if (!fanLock) digitalWrite(FAN_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(RELAY_PIN, LOW);
  }
  else {
    tempLevel = "DANGER!";
    if (!fanLock) digitalWrite(FAN_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(RELAY_PIN, LOW);
  }

  digitalWrite(RELAY_PIN, HIGH);
  relayState = 1;

  /* ---------- FAN AUTO CUTOFF TIMER ---------- */
  if (fanOn) {
    unsigned long d = millis() - fanStartTime;
    fanSec = 10 - d / 1000;
    if (fanSec <= 0) {
      digitalWrite(FAN_PIN, LOW);
      fanOn = false;
      fanLock = false;
      fanSec = 0;
    }
  }

  /* ---------- LCD PAGE ROTATION ---------- */
  if (millis() - lcdTimer > 2000) {
    lcdTimer = millis();
    lcdPage++;
    if (lcdPage > 2) lcdPage = 0;
    lcd.clear();
  }

  if (lcdPage == 0) {
    lcd.setCursor(0,0);
    lcd.print("Temp: ");
    lcd.print(currentTemp);
    lcd.print(" C");

    lcd.setCursor(0,1);
    lcd.print("LEVEL: ");
    lcd.print(tempLevel);
  }
  else if (lcdPage == 1) {
    lcd.setCursor(0,0);
    lcd.print("Smoke: ");
    lcd.print((int)(gasValue * 0.6));

    lcd.setCursor(0,1);
    lcd.print("CO: ");
    lcd.print(gasValue);
  }
  else if (lcdPage == 2) {
    lcd.setCursor(0,0);
    lcd.print("Relay Status:");
    lcd.setCursor(0,1);
    lcd.print(relayState ? "ON" : "OFF");
    lcd.setCursor(10,1);
    lcd.print(fanOn ? fanSec : 0);
  }

  /* ---------- CLOUD UPDATE ---------- */
  sendThingSpeak(currentTemp, gasValue, relayState);

  prevTemp = currentTemp;
  prevTime = now;

  delay(3000);
}
