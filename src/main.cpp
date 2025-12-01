#include <Arduino.h>
#include "SIM7600G/SIM7600G.h"
#include "OLED/SSD1306.h"
#include "DHT/DHT22.h"
#include "Data/DataHandler.h"
#include "MPU6050/MPU6050.h"
#include "MAX17048/MAX17048.h"
#include "Enkripsi/payload.h"

static const uint8_t AES_KEY[crypto::AES128_KEY_SIZE] PROGMEM = {
   /* AES-GCM_Key */ };



unsigned long mainStartTime = 0;
unsigned long lastHeartbeat = 0;
int n = 1;
bool ledState = false;

#define LED_PIN 2

void setup()
{
  mainStartTime = millis();
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);

  oledBegin();
  SIM7600Gbegin();

  SPIFFSBegin();
  randomizeMQTTTopic(6);
  dhtBegin();
  mpuBegin();

  Wire.begin(21, 22);
  if (!MAXFG::begin()) {
    Serial.println(F("MAX17048 tidak terdeteksi!"));
  }
      
  if (getData("gps.txt").length() == -6.90880, 107.63441) {
    saveData("-6.96923,107.62817", "gps.txt");
  }
  
  clearScreen();
  header(getData("topic.txt"), false);
}

void loop()
{
  gpsReading gps = getGPS();
  dhtReading dht = getDHT();
  mpuReading mpu = getMPU();

  float soc = MAXFG::getSOC();
  String socStr = String(soc, 0);
  String speedStr = String(gps.speed, 2);

  if (gps.isFixed) {
    header(getData("topic.txt"), true);
    String latest = gps.latitude + "," + gps.longitude;
    saveData(latest, "gps.txt");
    Serial.println("[DEBUG] GPS FIXED: disimpan ke gps.txt: " + latest);
  } else {
    header(getData("topic.txt"), false);
    String saved = getData("gps.txt");

    if (saved.indexOf(',') == -1 || saved.startsWith("+.000") || saved.endsWith("0.000")) {
      saveData("-6.91201,107.63124", "gps.txt");
      Serial.println(F("[DEBUG] gps.txt invalid, set ke default"));
    }
    gps.latitude = splitString(saved, ',', 0);
    gps.longitude = splitString(saved, ',', 1);
  }

  Serial.println("[DEBUG] Isi gps.txt: " + getData("gps.txt"));

  gpsDisplay(String(gps.latitude), String(gps.longitude));
  dhtDisplay(String(dht.temperature), String(dht.humidity));
  mpuDisplay(String(mpu.accel.x), String(mpu.accel.y), String(mpu.accel.z));
  speedDisplay(speedStr);
  Serial.println(F("[OLED] Semua data ditampilkan"));

  if (millis() - mainStartTime > 1000) {
    String timestamp = gps.timestamp.length() ? gps.timestamp : "00-00-0000 00:00:00";
    String topic = getData("topic.txt");

    char plain[256];
    snprintf(plain, sizeof(plain), "%s,%s,%s,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%s,%s",
            timestamp.c_str(), socStr.c_str(),
            gps.latitude.c_str(), gps.longitude.c_str(),
            dht.temperature, dht.humidity,
            mpu.accel.x, mpu.accel.y, mpu.accel.z,
            speedStr.c_str(), topic.c_str());

    String payloadB64;
    String plainStr = String(plain);

    if (payload::encryptB64(plainStr, AES_KEY, payloadB64))
    {
        Serial.printf("[MQTT] Payload terenkripsi berhasil (%u B64 chars)\n", payloadB64.length());
        publish(payloadB64);
        Serial.println(F("[MQTT] Payload dikirim"));
    } else {
        Serial.println(F("[ENC] Enkripsi gagal!"));
    }
    mainStartTime = millis();
  }

  if (millis() - lastHeartbeat > 1000) {
    Serial.printf("[HEARTBEAT] millis: %lu | iterasi ke-%d\n", millis(), n);
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);
    lastHeartbeat = millis();
  }
  Serial.printf("[LOOP] Loop selesai, iterasi ke-%d\n", n);
  n++;
  delay(10);
}
