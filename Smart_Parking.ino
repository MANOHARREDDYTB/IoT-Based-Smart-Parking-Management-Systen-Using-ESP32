#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =====================================================
// 1. USER CONFIGURATION - CHANGE THESE VALUES
// =====================================================

const char* WIFI_SSID     = "wifi_name";
const char* WIFI_PASSWORD = "password";

#define BOT_TOKEN " "
#define CHAT_ID   " "

const char* THINGSPEAK_WRITE_KEY = " ";

// =====================================================
// 2. ESP32 PIN CONFIGURATION
// =====================================================

const int IR_SLOT1_PIN = 25;
const int IR_SLOT2_PIN = 26;
const int IR_SLOT3_PIN = 27;
const int IR_ENTRY_PIN = 19;

const int SERVO_PIN = 18;
const int LCD_SDA_PIN = 21;
const int LCD_SCL_PIN = 22;
const int LDR_PIN = 34;
const int LED_PIN = 23;
const int BUZZER_PIN = 5;  // Active buzzer signal pin

// Most common digital IR modules output LOW on detection.
// If your sensor outputs HIGH on detection, change LOW to HIGH.
const int IR_ACTIVE_LEVEL = LOW;

// LDR calibration value; adjust after observing Serial Monitor.
const int DARK_THRESHOLD = 1500;
const int LDR_HYSTERESIS = 100;

// =====================================================
// 3. TIMING AND GATE CONFIGURATION
// =====================================================

const int GATE_CLOSED_ANGLE = 10;
const int GATE_OPEN_ANGLE = 120;

const unsigned long GATE_OPEN_TIME = 3000;
const unsigned long LCD_REFRESH_TIME = 2500;
const unsigned long THINGSPEAK_INTERVAL = 20000;
const unsigned long TELEGRAM_POLL_INTERVAL = 1500;
const unsigned long WIFI_RETRY_INTERVAL = 10000;
const unsigned long ALERT_COOLDOWN = 5000;
const unsigned long BUZZER_ON_TIME = 1000;   // buzzer ON for 1 second
const unsigned long BUZZER_OFF_TIME = 1000;  // buzzer OFF for 1 second

// =====================================================
// 4. OBJECTS
// =====================================================

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo gateServo;

WiFiClientSecure telegramClient;
UniversalTelegramBot bot(BOT_TOKEN, telegramClient);

WiFiClientSecure thingspeakClient;

// =====================================================
// 5. VARIABLES
// =====================================================

bool slotOccupied[3] = {false, false, false};
bool previousSlotOccupied[3] = {false, false, false};

bool entranceDetected = false;
bool previousEntranceDetected = false;

bool gateOpen = false;
bool isNight = false;

int availableSlots = 3;
int occupiedSlots = 0;
int ldrValue = 0;
int lcdPage = 0;

unsigned long gateOpenedAt = 0;
unsigned long lastLcdRefresh = 0;
unsigned long lastThingSpeakUpdate = 0;
unsigned long lastTelegramPoll = 0;
unsigned long lastWifiRetry = 0;
unsigned long lastFullAlert = 0;

bool initialSensorReadDone = false;

// Buzzer alarm state: beep only when all slots are full AND entrance IR detects a vehicle.
bool buzzerAlarmActive = false;
bool buzzerOutputOn = false;
unsigned long buzzerLastToggle = 0;

// =====================================================
// 6. SENSOR FUNCTIONS
// =====================================================

bool sensorDetected(int pin) {
  return digitalRead(pin) == IR_ACTIVE_LEVEL;
}

void readParkingSensors() {
  slotOccupied[0] = sensorDetected(IR_SLOT1_PIN);
  slotOccupied[1] = sensorDetected(IR_SLOT2_PIN);
  slotOccupied[2] = sensorDetected(IR_SLOT3_PIN);

  occupiedSlots = 0;

  for (int i = 0; i < 3; i++) {
    if (slotOccupied[i]) {
      occupiedSlots++;
    }
  }

  availableSlots = 3 - occupiedSlots;
  entranceDetected = sensorDetected(IR_ENTRY_PIN);
}

String slotStatusText(int index) {
  return slotOccupied[index] ? "OCCUPIED" : "FREE";
}

// =====================================================
// 7. PARKING STATUS MESSAGE
// =====================================================

String getParkingStatus() {
  String message = "";

  message += "🅿️ SMART PARKING STATUS\n\n";

  message += "Slot 1: ";
  message += slotStatusText(0);
  message += slotOccupied[0] ? " 🔴\n" : " 🟢\n";

  message += "Slot 2: ";
  message += slotStatusText(1);
  message += slotOccupied[1] ? " 🔴\n" : " 🟢\n";

  message += "Slot 3: ";
  message += slotStatusText(2);
  message += slotOccupied[2] ? " 🔴\n" : " 🟢\n";

  message += "\n🚗 Occupied: ";
  message += String(occupiedSlots);
  message += "/3\n";

  message += "🟢 Available: ";
  message += String(availableSlots);
  message += "/3\n";

  message += "🚧 Gate: ";
  message += gateOpen ? "OPEN\n" : "CLOSED\n";

  message += "💡 Night light: ";
  message += isNight ? "ON\n" : "OFF\n";

  message += "🚘 Entrance: ";
  message += entranceDetected ? "Vehicle detected\n"
                              : "Clear\n";

  if (availableSlots == 0) {
    message += "\n🚨 PARKING FULL!";
  }

  return message;
}

void sendTelegramMessage(String message) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Telegram skipped: Wi-Fi disconnected.");
    return;
  }

  bool sent = bot.sendMessage(CHAT_ID, message, "");

  if (sent) {
    Serial.println("Telegram message sent.");
  } else {
    Serial.println("Telegram message failed.");
  }
}

// =====================================================
// 8. WIFI CONNECTION
// =====================================================

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startAttempt < 15000) {
    delay(300);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Wi-Fi connected.");
    Serial.print("ESP32 IP address: ");
    Serial.println(WiFi.localIP());

    sendTelegramMessage(
      "✅ ESP32 Smart Parking System connected to Wi-Fi."
    );
  } else {
    Serial.println("Wi-Fi connection failed; will retry.");
  }
}

// =====================================================
// 9. GATE CONTROL
// =====================================================

void openGate() {
  if (availableSlots <= 0) {
    gateServo.write(GATE_CLOSED_ANGLE);
    gateOpen = false;

    Serial.println("Gate denied: parking is full.");

    unsigned long now = millis();

    if (now - lastFullAlert >= ALERT_COOLDOWN) {
      sendTelegramMessage(
        "🚨 PARKING FULL!\n"
        "⛔ Gate remains CLOSED.\n"
        "No available parking slots."
      );

      lastFullAlert = now;
    }

    return;
  }

  if (!gateOpen) {
    gateServo.write(GATE_OPEN_ANGLE);
    gateOpen = true;
    gateOpenedAt = millis();

    Serial.println("Gate opened: parking space available.");

    String message = "🚗 Vehicle detected at entrance!\n";
    message += "✅ Space available: ";
    message += String(availableSlots);
    message += "\n🚧 Gate OPEN for 3 seconds.";

    sendTelegramMessage(message);
  }
}

void closeGate() {
  gateServo.write(GATE_CLOSED_ANGLE);
  gateOpen = false;

  Serial.println("Gate closed.");
}

// =====================================================
// 10. AUTOMATIC LIGHT CONTROL
// =====================================================

void updateLighting() {
  ldrValue = digitalRead(LDR_PIN);

  // The configured divider normally gives a lower reading
  // in darkness. Adjust if your LDR wiring differs.
  if (ldrValue==1) {
    isNight = true;
  } else{
    isNight = false;
  }

  digitalWrite(LED_PIN, isNight ? HIGH : LOW);
}

// =====================================================
// 10A. FULL-PARKING BUZZER ALARM
// =====================================================

void updateBuzzer() {
  // Beep only while all three slots are occupied and a vehicle is
  // detected at the entrance. This is non-blocking, so sensors,
  // Telegram, LCD, and ThingSpeak can continue to run.
  const bool alarmCondition = (availableSlots == 0 && entranceDetected);
  const unsigned long now = millis();

  // If the alarm condition clears, turn the buzzer off immediately.
  if (!alarmCondition) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerOutputOn = false;
    buzzerAlarmActive = false;
    buzzerLastToggle = now;
    return;
  }

  // Start each new alarm with a full 1-second ON period.
  if (!buzzerAlarmActive) {
    buzzerAlarmActive = true;
    buzzerOutputOn = true;
    buzzerLastToggle = now;
    digitalWrite(BUZZER_PIN, HIGH);
    Serial.println("BUZZER ON: parking full; vehicle at entrance.");
    return;
  }

  // Hold the current output for its full interval, then change phase.
  const unsigned long phaseDuration =
      buzzerOutputOn ? BUZZER_ON_TIME : BUZZER_OFF_TIME;

  if (now - buzzerLastToggle >= phaseDuration) {
    buzzerOutputOn = !buzzerOutputOn;
    digitalWrite(BUZZER_PIN, buzzerOutputOn ? HIGH : LOW);
    buzzerLastToggle = now;

    Serial.println(buzzerOutputOn ? "BUZZER ON" : "BUZZER OFF");
  }
}

// =====================================================
// 11. LCD DISPLAY
// =====================================================

void updateLCD() {
  if (millis() - lastLcdRefresh < LCD_REFRESH_TIME) {
    return;
  }

  lastLcdRefresh = millis();

  lcd.clear();

  if (availableSlots == 0 && lcdPage == 0) {
    lcd.setCursor(0, 0);
    lcd.print("!!! PARKING FULL");
    lcd.setCursor(0, 1);
    lcd.print("Gate: CLOSED");
  } else if (lcdPage == 0) {
    lcd.setCursor(0, 0);
    lcd.print("S1:");
    lcd.print(slotOccupied[0] ? "FULL " : "FREE ");
    lcd.print("S2:");
    lcd.print(slotOccupied[1] ? "FULL" : "FREE");
  } else if (lcdPage == 1) {
    lcd.setCursor(0, 0);
    lcd.print("S3:");
    lcd.print(slotOccupied[2] ? "FULL " : "FREE ");
    lcd.print("Avail:");
    lcd.print(availableSlots);

    lcd.setCursor(0, 1);
    lcd.print("Occupied:");
    lcd.print(occupiedSlots);
    lcd.print("/3");
  } else {
    lcd.setCursor(0, 0);
    lcd.print("Gate:");
    lcd.print(gateOpen ? "OPEN " : "CLOSED");

    lcd.setCursor(0, 1);
    lcd.print("Light:");
    lcd.print(isNight ? "NIGHT ON" : "DAY OFF");
  }

  lcdPage = (lcdPage + 1) % 3;
}

// =====================================================
// 12. THINGSPEAK CLOUD UPLOAD
// =====================================================

void uploadThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("ThingSpeak skipped: no Wi-Fi.");
    return;
  }

  String url = "/update?api_key=";
  url += THINGSPEAK_WRITE_KEY;

  // 1 = occupied; 0 = free
  url += "&field1=" + String(slotOccupied[0] ? 1 : 0);
  url += "&field2=" + String(slotOccupied[1] ? 1 : 0);
  url += "&field3=" + String(slotOccupied[2] ? 1 : 0);
  url += "&field4=" + String(availableSlots);
  url += "&field5=" + String(entranceDetected ? 1 : 0);
  url += "&field6=" + String(gateOpen ? 1 : 0);
  url += "&field7=" + String(isNight ? 1 : 0);
  url += "&field8=" + String(occupiedSlots);

  Serial.println("Uploading data to ThingSpeak...");

  thingspeakClient.setInsecure();  // Prototype only
  thingspeakClient.setTimeout(5000);

  if (!thingspeakClient.connect("api.thingspeak.com", 443)) {
    Serial.println("ThingSpeak connection failed.");
    thingspeakClient.stop();
    return;
  }

  thingspeakClient.print(
    String("GET ") + url + " HTTP/1.1\r\n" +
    "Host: api.thingspeak.com\r\n" +
    "Connection: close\r\n\r\n"
  );

  // The HTTP response starts with a status line.
  String response = thingspeakClient.readStringUntil('\n');
  Serial.print("ThingSpeak response: ");
  Serial.println(response);

  // Drain remaining response data.
  unsigned long readStart = millis();

  while (millis() - readStart < 1500) {
    while (thingspeakClient.available()) {
      thingspeakClient.read();
      readStart = millis();
    }

    if (!thingspeakClient.connected() &&
        !thingspeakClient.available()) {
      break;
    }

    delay(10);
  }

  thingspeakClient.stop();
  Serial.println("ThingSpeak request completed.");
}

// =====================================================
// 13. TELEGRAM COMMANDS
// =====================================================

void checkTelegramMessages() {
  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  int count = bot.getUpdates(bot.last_message_received + 1);

  while (count > 0) {
    for (int i = 0; i < count; i++) {
      String chatId = bot.messages[i].chat_id;
      String text = bot.messages[i].text;

      // Respond only to the configured chat ID.
      if (chatId != String(CHAT_ID)) {
        continue;
      }

      if (text == "/start" || text == "/help") {
        String reply = "🅿️ Smart Parking Bot\n\n";
        reply += "/status - Current parking status\n";
        reply += "/help - Show commands";

        sendTelegramMessage(reply);
      } else if (text == "/status") {
        sendTelegramMessage(getParkingStatus());
      }
    }

    count = bot.getUpdates(bot.last_message_received + 1);
  }
}

// =====================================================
// 14. DETECT SLOT CHANGES
// =====================================================

void reportSlotChanges() {
  for (int i = 0; i < 3; i++) {
    if (slotOccupied[i] != previousSlotOccupied[i]) {
      String message = "🅿️ Parking Slot ";
      message += String(i + 1);

      if (slotOccupied[i]) {
        message += " is now OCCUPIED 🔴";
      } else {
        message += " is now FREE 🟢";
      }

      message += "\n\n";
      message += getParkingStatus();

      sendTelegramMessage(message);

      previousSlotOccupied[i] = slotOccupied[i];
    }
  }
}

// =====================================================
// 15. SETUP
// =====================================================

void setup() {
  Serial.begin(115200);

  pinMode(IR_SLOT1_PIN, INPUT);
  pinMode(IR_SLOT2_PIN, INPUT);
  pinMode(IR_SLOT3_PIN, INPUT);
  pinMode(IR_ENTRY_PIN, INPUT);

  pinMode(LDR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  analogReadResolution(12);  // ADC range 0-4095

  Wire.begin(LCD_SDA_PIN, LCD_SCL_PIN);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("SMART PARKING");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  gateServo.setPeriodHertz(50);
  gateServo.attach(SERVO_PIN, 500, 2400);
  gateServo.write(GATE_CLOSED_ANGLE);

  gateOpen = false;

  // Telegram TLS configuration. For a prototype only.
  telegramClient.setInsecure();

  readParkingSensors();
  updateLighting();

  // Store initial states so startup does not trigger
  // false slot-change alerts.
  for (int i = 0; i < 3; i++) {
    previousSlotOccupied[i] = slotOccupied[i];
  }

  previousEntranceDetected = entranceDetected;
  initialSensorReadDone = true;

  Serial.println();
  Serial.println("Smart Parking System starting.");

  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    sendTelegramMessage(getParkingStatus());
  }

  // First cloud upload is scheduled after startup.
  lastThingSpeakUpdate = millis();

  lcd.clear();
  Serial.println("Setup complete.");
}

// =====================================================
// 16. MAIN LOOP
// =====================================================

void loop() {
  unsigned long now = millis();

  // Retry Wi-Fi connection without permanently stopping
  // local parking operation.
  if (WiFi.status() != WL_CONNECTED &&
      now - lastWifiRetry >= WIFI_RETRY_INTERVAL) {
    lastWifiRetry = now;
    connectWiFi();
  }

  // Read all sensors.
  readParkingSensors();
  updateLighting();
  updateBuzzer();

  // Report parking slot state changes.
  reportSlotChanges();

  // Entrance sensor: trigger only on a new detection.
  if (entranceDetected && !previousEntranceDetected) {
    openGate();
  }

  previousEntranceDetected = entranceDetected;

  // Close gate after its timed opening period.
  if (gateOpen &&
      now - gateOpenedAt >= GATE_OPEN_TIME) {
    closeGate();
  }

  // Refresh LCD independently of cloud updates.
  updateLCD();

  // Upload the latest snapshot every 20 seconds.
  if (now - lastThingSpeakUpdate >= THINGSPEAK_INTERVAL) {
    lastThingSpeakUpdate = now;
    uploadThingSpeak();
  }

  // Poll Telegram commands.
  if (now - lastTelegramPoll >= TELEGRAM_POLL_INTERVAL) {
    lastTelegramPoll = now;
    checkTelegramMessages();
  }

  // Serial debugging information.
  static unsigned long lastSerialPrint = 0;

  if (now - lastSerialPrint >= 2000) {
    lastSerialPrint = now;

    Serial.print("S1=");
    Serial.print(slotOccupied[0] ? "FULL" : "FREE");

    Serial.print(" S2=");
    Serial.print(slotOccupied[1] ? "FULL" : "FREE");

    Serial.print(" S3=");
    Serial.print(slotOccupied[2] ? "FULL" : "FREE");

    Serial.print(" Available=");
    Serial.print(availableSlots);

    Serial.print(" Entrance=");
    Serial.print(entranceDetected ? "YES" : "NO");

    Serial.print(" Gate=");
    Serial.print(gateOpen ? "OPEN" : "CLOSED");

    Serial.print(" LDR=");
    Serial.print(ldrValue);

    Serial.print(" Night=");
    Serial.print(isNight ? "YES" : "NO");
    Serial.print(" Buzzer=");
    Serial.println(buzzerOutputOn ? "ON" : "OFF");
  }

  delay(20);
}
