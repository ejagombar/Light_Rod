#include <Arduino.h>
#include <Wire.h>

// ================= I2C =================
#define AS5600_ADDR 0x36
#define I2C_SDA D4
#define I2C_SCL D5

// ================= VARIABLES =================
int rawAngle;
float angleDeg = 0.0;
float previousAngleDeg = 0.0;

// Filter variables
float velocityDegPerSec = 0.0;
float filteredVelocity = 0.0;
float rpm = 0.0;

// TUNING PARAMETER:
// 1.0 = No filter (raw data)
// 0.1 = Very smooth (slow response)
// 0.3 - 0.5 is usually a good starting point
float filterAlpha = 0.3;

unsigned long previousTime = 0;

// ================= AS5600 FUNCTIONS =================
float readAngleDeg() {
    Wire.beginTransmission(AS5600_ADDR);
    Wire.write(0x0C);
    Wire.endTransmission();

    // Request 2 bytes to prevent "atomicity" errors
    Wire.requestFrom(AS5600_ADDR, 2);

    if (Wire.available() >= 2) {
        int highbyte = Wire.read();
        int lowbyte = Wire.read();
        rawAngle = ((highbyte << 8) | lowbyte) & 0x0FFF;
    }

    return rawAngle * 0.087890625;
}

void checkMagnetPresence() {
    int magnetStatus = 0;
    while ((magnetStatus & 0x20) != 0x20) {
        Wire.beginTransmission(AS5600_ADDR);
        Wire.write(0x0B);
        Wire.endTransmission();
        Wire.requestFrom(AS5600_ADDR, 1);

        if (Wire.available())
            magnetStatus = Wire.read();

        Serial.print("Magnet status: ");
        Serial.println(magnetStatus, BIN);
        delay(200);
    }
    Serial.println("Magnet detected and OK");
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("AS5600 Angle + Velocity Started");

    Wire.begin(I2C_SDA, I2C_SCL);

    Wire.setClock(100000);

    checkMagnetPresence();

    previousTime = millis();
    previousAngleDeg = readAngleDeg();
}

void loop() {
    unsigned long currentTime = millis();
    float dt = (currentTime - previousTime) / 1000.0;

    if (dt >= 0.05) {
        angleDeg = readAngleDeg();

        float deltaAngle = angleDeg - previousAngleDeg;

        // Handle wrap-around
        if (deltaAngle > 180)
            deltaAngle -= 360;
        if (deltaAngle < -180)
            deltaAngle += 360;

        // 1. Calculate Raw Velocity
        velocityDegPerSec = deltaAngle / dt;

        // 2. Apply Low Pass Filter (Exponential Moving Average)
        // Formula: Output = (alpha * new) + ((1 - alpha) * old)
        filteredVelocity = (filterAlpha * velocityDegPerSec) + ((1.0 - filterAlpha) * filteredVelocity);

        // 3. Calculate RPM from Filtered Velocity
        rpm = filteredVelocity / 6.0;

        Serial.print("Angle: ");
        Serial.print(angleDeg, 2);
        Serial.print(" deg | Vel (Raw): ");
        Serial.print(velocityDegPerSec, 2);
        Serial.print(" | Vel (Filt): ");
        Serial.print(filteredVelocity, 2);
        Serial.print(" | RPM: ");
        Serial.println(rpm, 2);

        previousAngleDeg = angleDeg;
        previousTime = currentTime;
    }
}
