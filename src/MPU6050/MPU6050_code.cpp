#include "MPU6050.h"
#include <EEPROM.h>

#define EEPROM_SIZE 64
#define EEPROM_ADDR_X_OFFSET 0
#define EEPROM_ADDR_Y_OFFSET 4
#define EEPROM_ADDR_Z_OFFSET 8
#define EEPROM_ADDR_FLAG     12
#define CALIB_DONE_FLAG      0xA5

Adafruit_MPU6050 mpu;

void mpuBegin() {
    if (!mpu.begin()) {
        Serial.println("MPU6050 tidak terdeteksi!");
        return;
    }

    EEPROM.begin(EEPROM_SIZE);

    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_5_HZ);
}

bool offsetReady = false;
const int calibSampleCount = 1000;
int calibIndex = 0;

float xCalibSum = 0.0, yCalibSum = 0.0, zCalibSum = 0.0;
float xOffset = 0.0, yOffset = 0.0, zOffset = 0.0;

float readFloatFromEEPROM(int addr) {
    float val;
    EEPROM.get(addr, val);
    return (isnan(val) || val < -100.0 || val > 100.0) ? 0.0 : val;
}

void writeFloatToEEPROM(int addr, float val) {
    EEPROM.put(addr, val);
    EEPROM.commit();
}

mpuReading getMPU() {
    static bool firstCheck = true;
    if (firstCheck) {
        uint8_t flag = EEPROM.read(EEPROM_ADDR_FLAG);
        if (flag == CALIB_DONE_FLAG) {
            xOffset = readFloatFromEEPROM(EEPROM_ADDR_X_OFFSET);
            yOffset = readFloatFromEEPROM(EEPROM_ADDR_Y_OFFSET);
            zOffset = readFloatFromEEPROM(EEPROM_ADDR_Z_OFFSET);

            offsetReady = true;

            Serial.println("[MPU] Offset dari EEPROM digunakan:");
            Serial.printf("X: %.4f | Y: %.4f | Z: %.4f\n", xOffset, yOffset, zOffset);
        } else {
            Serial.println("[MPU] EEPROM kosong, kalibrasi dimulai...");
        }
        firstCheck = false;
    }

    static unsigned long lastTime = millis();
    unsigned long currentTime = millis();
    float deltaTime = (currentTime - lastTime) / 1000.0;
    lastTime = currentTime;

    mpuReading reading = {};
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    float ax = a.acceleration.x;
    float ay = a.acceleration.y;
    float az = a.acceleration.z;

    if (!offsetReady && calibIndex < calibSampleCount) {
        if (!isnan(ax) && !isnan(ay) && !isnan(az)) {
            xCalibSum += ax;
            yCalibSum += ay;
            zCalibSum += az;
            calibIndex++;
        }

        if (calibIndex == calibSampleCount) {
            float newXOffset = xCalibSum / calibSampleCount;
            float newYOffset = yCalibSum / calibSampleCount;
            float newZOffset = zCalibSum / calibSampleCount;

            writeFloatToEEPROM(EEPROM_ADDR_X_OFFSET, newXOffset);
            writeFloatToEEPROM(EEPROM_ADDR_Y_OFFSET, newYOffset);
            writeFloatToEEPROM(EEPROM_ADDR_Z_OFFSET, newZOffset);
            EEPROM.write(EEPROM_ADDR_FLAG, CALIB_DONE_FLAG);
            EEPROM.commit();

            xOffset = newXOffset;
            yOffset = newYOffset;
            zOffset = newZOffset;
            offsetReady = true;

            Serial.println("[MPU] Kalibrasi selesai & disimpan ke EEPROM:");
            Serial.printf("X: %.4f | Y: %.4f | Z: %.4f\n", xOffset, yOffset, zOffset);
        }
    }

    if (offsetReady) {
        ax -= xOffset;
        ay -= yOffset;
        az -= zOffset;
    }

    float vx = ax * deltaTime;
    float vy = ay * deltaTime;
    float vz = az * deltaTime;

    reading.accel.x = abs(vx);
    reading.accel.y = abs(vy);
    reading.accel.z = abs(vz);

    return reading;
}