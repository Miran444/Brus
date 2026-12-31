#ifndef AS5600_H
#define AS5600_H

#include <Arduino.h>
#include <Wire.h>
#include "config.h"

// AS5600 Register adresy
#define AS5600_RAW_ANGLE_H  0x0C
#define AS5600_RAW_ANGLE_L  0x0D
#define AS5600_ANGLE_H      0x0E
#define AS5600_ANGLE_L      0x0F
#define AS5600_STATUS       0x0B
#define AS5600_AGC          0x1A
#define AS5600_MAGNITUDE_H  0x1B
#define AS5600_MAGNITUDE_L  0x1C

class AS5600 {
private:
    TwoWire* wire;
    uint8_t i2cAddress;
    
    // Trenutne vrednosti
    float currentAngle;         // Trenutni kot (0-360°)
    uint16_t rawAngle;          // Surova 12-bit vrednost
    
    // Detekcija naklona - ZASTARELO, ni več v uporabi
    // bool tiltDetected;          // Ali je kot < TILT_ANGLE_THRESHOLD
    // bool lastTiltState;         // Za histereza
    
    // Status
    bool sensorPresent;
    uint8_t magnetStatus;
    
    // Simulator mode (ko senzor ni prisoten)
    float simulatedAngle;  // Simuliran kot za testiranje brez senzorja
    
    // I2C funkcije
    uint16_t readRawAngle();
    uint8_t readRegister8(uint8_t reg);
    uint16_t readRegister16(uint8_t regH, uint8_t regL);
    bool tryReadRegister16(uint8_t regH, uint16_t& value);
    
public:
    AS5600();
    
    bool begin(TwoWire* i2c = &Wire);
    void update();
    
    // Branje kota
    float getAngle();                       // Vrne trenutni kot (0-360°)
    float getCalibratedAngle(float offset = 0.0);  // Vrne kalibriran kot z offsetom
    bool readCalibratedAngle(float offset, float& angle);
    uint16_t getRawValue() { return rawAngle; }
    
    // Detekcija naklona - ZASTARELO, ni več v uporabi
    // bool isTiltAngleReached();      // Ali je kot < TILT_ANGLE_THRESHOLD
    
    // Status
    bool isSensorPresent() { return sensorPresent; }
    bool isMagnetDetected();        // Ali je magnet prisoten
    uint8_t getCachedMagnetStatus() const { return magnetStatus; }
    uint8_t getMagnetStatus();      // Prebere svež status register
    uint16_t getMagnetStrength();
    uint8_t getAGC();               // Preberi AGC vrednost (0-128 @ 3.3V)
    bool isMagnetOptimal();         // Ali je razdalja magneta optimalna
    
    // Debug
    void printStatus();
    
    // Simulator mode (za testiranje brez senzorja)
    void setSimulatedAngle(float angle) { simulatedAngle = angle; }
    float getSimulatedAngle() { return simulatedAngle; }
};

#endif // AS5600_H
