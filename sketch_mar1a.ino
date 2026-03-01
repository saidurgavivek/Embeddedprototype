#include <WiFi.h>
#include <WebServer.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <Wire.h>
#include <MPU6050.h>
#include <AESLib.h>  // ESP32-compatible fork, https://github.com/DavyLandman/AESLib

// ===================== AES Setup =====================
AESLib aesLib;
byte aes_key[16] = { 'T','h','i','s','I','s','A','K','e','y','1','2','3','4','5','6' };
byte aes_iv[16]  = { 'I','n','i','t','V','e','c','t','o','r','1','2','3','4','5','6' };

// ===================== GPS Setup =====================
TinyGPSPlus gps;
HardwareSerial gpsSerial(2); // UART2
#define GPS_RX 4
#define GPS_TX 15

// ===================== IMU Setup =====================
MPU6050 imu;

// ===================== Ultrasonic =====================
#define TRIG_PIN 12
#define ECHO_PIN 13

// ===================== Motor Driver =====================
#define IN1 25
#define IN2 26
#define IN3 27
#define IN4 14

// ===================== WiFi & Server =====================
const char* ssid = "Lucifer";
const char* password = "12345678";
WebServer server(80);

// ===================== AES Functions =====================
String encryptData(String msg) {
  char encrypted[256];
  int len = aesLib.encrypt64((byte*)msg.c_str(), msg.length(), encrypted, aes_key, sizeof(aes_key)*8, aes_iv);
  encrypted[len] = '\0';
  return String(encrypted);
}

String decryptData(String encryptedMsg) {
  byte decrypted[256];
  int len = aesLib.decrypt64((char*)encryptedMsg.c_str(), encryptedMsg.length(), decrypted, aes_key, sizeof(aes_key)*8, aes_iv);
  decrypted[len] = '\0';
  return String((char*)decrypted);
}

// ===================== Ultrasonic Function =====================
float readUltrasonic() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH);
  return (duration / 58.0) / 100.0; // meters
}

// ===================== Motor Functions =====================
void moveForward()  { digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW);}
void moveBackward() { digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH);}
void turnLeft()     { digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW);}
void turnRight()    { digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH);}
void stopMotors()   { digitalWrite(IN1,LOW); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,LOW);}
void avoidObstacle(){ stopMotors(); delay(500); turnLeft(); delay(1000); stopMotors();}

// ===================== Web Handlers =====================
void handleForward()  { moveForward();  server.send(200,"text/plain","Forward"); }
void handleBackward() { moveBackward(); server.send(200,"text/plain","Backward"); }
void handleLeft()     { turnLeft();    server.send(200,"text/plain","Left"); }
void handleRight()    { turnRight();   server.send(200,"text/plain","Right"); }
void handleStop()     { stopMotors();  server.send(200,"text/plain","Stop"); }

// ===================== Setup =====================
void setup() {
  Serial.begin(115200);

  // GPS
  gpsSerial.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);

  // IMU
  Wire.begin();
  imu.initialize();

  // Ultrasonic
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Motors
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  // WiFi AP
  WiFi.softAP(ssid,password);
  Serial.println("WiFi AP started");

  // ESPIX server routes
  server.on("/forward", handleForward);
  server.on("/backward", handleBackward);
  server.on("/left", handleLeft);
  server.on("/right", handleRight);
  server.on("/stop", handleStop);

  server.begin();
  Serial.println("Web server ready");
}

// ===================== Loop =====================
void loop() {
  server.handleClient();

  // GPS reading
  while(gpsSerial.available() > 0){
    gps.encode(gpsSerial.read());
    if(gps.location.isUpdated()){
      String gpsData = "Lat:" + String(gps.location.lat(),6) + " Lng:" + String(gps.location.lng(),6);
      String encryptedGPS = encryptData(gpsData);
      Serial.println("Encrypted GPS: " + encryptedGPS);

      String decryptedGPS = decryptData(encryptedGPS);
      Serial.println("Decrypted GPS: " + decryptedGPS);
    }
  }

  // IMU reading
  int16_t ax,ay,az;
  imu.getAcceleration(&ax,&ay,&az);
  String imuData = "AX:" + String(ax) + " AY:" + String(ay) + " AZ:" + String(az);
  String encryptedIMU = encryptData(imuData);
  Serial.println("Encrypted IMU: " + encryptedIMU);
  String decryptedIMU = decryptData(encryptedIMU);
  Serial.println("Decrypted IMU: " + decryptedIMU);

  // Ultrasonic
  float distance = readUltrasonic();
  Serial.printf("Distance: %.2f m\n", distance);
  if(distance<0.2) avoidObstacle();
}