#include <WiFi.h>
#include <FirebaseESP32.h>
#include <RTClib.h>
#include <ESP32Servo.h>
#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// Wi-Fi credentials
#define WIFI_SSID "RASITH WIFI"
#define WIFI_PASSWORD "HARithRAsith"

// Firebase project details
#define FIREBASE_HOST "https://tablet-dispenser-6a5f0-default-rtdb.asia-southeast1.firebasedatabase.app/"
#define FIREBASE_AUTH "PmAgawjgCexrOwBjAlB8LCIb0rMgDq0tc6cnlsWX"

// Servo pins
#define SERVO_A_PIN 13
#define SERVO_B_PIN 12
#define SERVO_C_PIN 14

// DFPlayer Mini
SoftwareSerial mySerial(16, 17); // RX, TX
DFRobotDFPlayerMini myDFPlayer;

Servo servoA, servoB, servoC;
RTC_DS3231 rtc;

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

void connectToWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\nConnected to Wi-Fi");
}

bool timeMatches(String firebaseTime, int nowHour, int nowMinute) {
  int hour, minute;
  char meridian[3];

  if (sscanf(firebaseTime.c_str(), "%d.%d %2s", &hour, &minute, meridian) == 3) {
    if (strcmp(meridian, "PM") == 0 && hour != 12) hour += 12;
    if (strcmp(meridian, "AM") == 0 && hour == 12) hour = 0;
    return (nowHour == hour && nowMinute == minute);
  }
  return false;
}

void dispense(Servo& servo, int count) {
  for (int i = 0; i < count; i++) {
    servo.write(90);
    delay(500);
    servo.write(0);
    delay(500);
  }
}

void setup() {
  Serial.begin(115200);
  connectToWiFi();

  // RTC
  if (!rtc.begin()) {
    Serial.println("RTC not found!");
    while (1);
  }

  if (rtc.lostPower()) {
    rtc.adjust(DateTime(__DATE__, __TIME__));
  }

  // Firebase
  config.host = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_AUTH;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // Servos
  servoA.attach(SERVO_A_PIN);
  servoB.attach(SERVO_B_PIN);
  servoC.attach(SERVO_C_PIN);
  servoA.write(0);
  servoB.write(0);
  servoC.write(0);

  // DFPlayer Mini
  mySerial.begin(9600);
  Serial.println("Initializing DFPlayer Mini...");
  if (!myDFPlayer.begin(mySerial)) {
    Serial.println("Unable to begin DFPlayer. Check connections and SD card.");
    while (true);
  }
  myDFPlayer.volume(27); // Set volume
  Serial.println("DFPlayer ready.");
}

void loop() {
  DateTime now = rtc.now();

  if (Firebase.getString(fbdo, "/schedule/time")) {
    String scheduleTime = fbdo.stringData();

    if (timeMatches(scheduleTime, now.hour(), now.minute())) {
      Serial.println("Scheduled time matched. Dispensing tablets...");

      // Play alert sound (0001.mp3)
      myDFPlayer.play(1);

      int typeA = Firebase.getInt(fbdo, "/schedule/tablets/Type_A") ? fbdo.intData() : 0;
      int typeB = Firebase.getInt(fbdo, "/schedule/tablets/Type_B") ? fbdo.intData() : 0;
      int typeC = Firebase.getInt(fbdo, "/schedule/tablets/Type_C") ? fbdo.intData() : 0;

      dispense(servoA, typeA);
      dispense(servoB, typeB);
      dispense(servoC, typeC);

      // Clear the schedule after dispensing
      if (Firebase.deleteNode(fbdo, "/schedule")) {
        Serial.println("Schedule cleared after dispensing.");
      } else {
        Serial.print("Failed to clear schedule: ");
        Serial.println(fbdo.errorReason());
      }

      delay(60000); // Prevent retrigger in same minute
    }
  } else {
    Serial.print("Failed to get time: ");
    Serial.println(fbdo.errorReason());
  }

  delay(10000); // Check every second
}
