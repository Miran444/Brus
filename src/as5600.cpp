#include "as5600.h"
#include <DebugSerial.h>

/**
 * @brief Konstruktor inicializira privzete vrednosti AS5600 senzorja.
 */
AS5600::AS5600() {
    wire = nullptr;
    i2cAddress = AS5600_ADDRESS;
    currentAngle = 0.0;
    rawAngle = 0;
    // ZASTARELO - TILT funkcionalnost ni več v uporabi
    // tiltDetected = false;
    // lastTiltState = false;
    sensorPresent = false;
    magnetStatus = 0;
    simulatedAngle = 45.0;  // Default simulirana vrednost
}

/**
 * @brief Inicializira I2C senzor AS5600.
 * @param i2c Kazalec na I2C vodilo.
 * @return true, če je senzor najden in uspešno inicializiran.
 */
bool AS5600::begin(TwoWire* i2c) {
    wire = i2c;
    
    // Preveri če je senzor prisoten
    wire->beginTransmission(i2cAddress);
    uint8_t error = wire->endTransmission();
    
    if (error == 0) {
        sensorPresent = true;
        Serial.println("AS5600 magnetic encoder najden!");
        
        // Prvi odčitek
        update();
        printStatus();
        
        return true;
    } else {
        sensorPresent = false;
        Debug.error("AS5600 ni najden na I2C vodilu; aktiven bo simulator");
        return false;
    }
}

/**
 * @brief Prebere 8-bitno vrednost iz registra senzorja.
 * @param reg Naslov registra.
 * @return Prebrana vrednost registra.
 */
uint8_t AS5600::readRegister8(uint8_t reg) {
    wire->beginTransmission(i2cAddress);
    wire->write(reg);
    wire->endTransmission();
    
    wire->requestFrom(i2cAddress, (uint8_t)1);
    if (wire->available()) {
        return wire->read();
    }
    return 0;
}

/**
 * @brief Prebere 16-bitno vrednost iz para registrskih adres.
 * @param regH Adresa višjega bajta.
 * @param regL Adresa nižjega bajta.
 * @return Prebrana 16-bitna vrednost ali 0 ob napaki.
 */
uint16_t AS5600::readRegister16(uint8_t regH, uint8_t regL) {
    // POMEMBNO: Preberi oba byte-a v ENI I2C transakciji!
    // Če preberemo v dveh ločenih transakcijah, se lahko register posodobi vmes
    // in dobimo "glitch" (HIGH byte od enega odčitka, LOW byte od drugega)

    uint16_t value;
    return tryReadRegister16(regH, value) ? value : 0;
}

/**
 * @brief Poskuša prebrati 16-bitno vrednost z eno I2C transakcijo.
 * @param regH Adresa začetnega registra.
 * @param value Referenca za shranjen prebran rezultat.
 * @return true, če je bil prebir uspešen.
 */
bool AS5600::tryReadRegister16(uint8_t regH, uint16_t& value) {
    wire->beginTransmission(i2cAddress);
    wire->write(regH);  // Nastavi naslov na HIGH byte
    if (wire->endTransmission(false) != 0) return false;
    
    // Preberi 2 byte-a naenkrat (HIGH in LOW)
    if (wire->requestFrom(i2cAddress, (uint8_t)2) != 2) return false;
    
    if (wire->available() >= 2) {
        uint8_t highByte = wire->read();
        uint8_t lowByte = wire->read();
        value = (highByte << 8) | lowByte;
        return true;
    }
    return false;
}

/**
 * @brief Prebere surovi 12-bitni kot iz AS5600 registra.
 * @return Surova vrednost kota.
 */
uint16_t AS5600::readRawAngle() {
    return readRegister16(AS5600_RAW_ANGLE_H, AS5600_RAW_ANGLE_L);
}

/**
 * @brief Posodobi trenutni kot in stanje magneta senzorja.
 */
void AS5600::update() {
    if (!sensorPresent) {
        // Simulator mode - uporabi simuliran kot
        currentAngle = simulatedAngle;
        
        // ZASTARELO - Detekcija naklona za simuliran kot (uporablja surovi kot brez offseta)
        // if (!lastTiltState) {
        //     if (currentAngle <= TILT_ANGLE_THRESHOLD) {
        //         tiltDetected = true;
        //         lastTiltState = true;
        //     }
        // } else {
        //     if (currentAngle > (TILT_ANGLE_THRESHOLD + ANGLE_HYSTERESIS)) {
        //         tiltDetected = false;
        //         lastTiltState = false;
        //     } else {
        //         tiltDetected = true;
        //     }
        // }
        return;
    }
    
    // Preberi surovi kot
    rawAngle = readRawAngle();
    
    // Pretvori v stopinje (12-bit = 4096 korakov za 360°)
    currentAngle = (rawAngle * 360.0) / 4096.0;
    
    // Preveri status magneta
    magnetStatus = readRegister8(AS5600_STATUS);
    
    // ZASTARELO - Detekcija naklona z histerezo (uporablja surovi kot brez offseta)
    // if (!lastTiltState) {
    //     // Če še ni bil detektiran naklon, preveri če smo pod pragom
    //     if (currentAngle <= TILT_ANGLE_THRESHOLD) {
    //         tiltDetected = true;
    //         lastTiltState = true;
    //     }
    // } else {
    //     // Če je bil že detektiran, potrebujemo histereza (kot mora biti > prag + histereza)
    //     if (currentAngle > (TILT_ANGLE_THRESHOLD + ANGLE_HYSTERESIS)) {
    //         tiltDetected = false;
    //         lastTiltState = false;
    //     } else {
    //         tiltDetected = true;
    //     }
    // }
}

// Opomba: calibrateZero() in setAngleOffset() so odstranjene.
// Offset se sedaj upravlja eksterno (as5600AngleOffset v main.cpp)

/**
 * @brief Vrne zadnji posodobljeni surovi kot.
 * @return Kot v stopinjah v območju 0–360°.
 */
float AS5600::getAngle() {
    return currentAngle;
}

/**
 * @brief Izračuna kalibriran kot z upoštevanjem podanega offseta.
 * @param offset Offset kota v stopinjah.
 * @return Normaliziran kalibriran kot.
 */
float AS5600::getCalibratedAngle(float offset) {
    // Izračuna kalibriran kot z upoštevanjem offseta
    float calibrated = currentAngle - offset;
    
    // Normaliziraj na 0-360°
    if (calibrated < 0) {
        calibrated += 360.0;
    } else if (calibrated >= 360.0) {
        calibrated -= 360.0;
    }
    
    return calibrated;
}

/**
 * @brief Neposredno prebere in potrdi kalibriran kot iz senzorja.
 * @param offset Offset kota v stopinjah.
 * @param angle Referenca za shranjen izračunan kot.
 * @return true, če je odčitek veljaven.
 */
bool AS5600::readCalibratedAngle(float offset, float& angle) {
    if (!sensorPresent || !wire || !(getMagnetStatus() & 0x20)) return false;

    uint16_t raw;
    if (!tryReadRegister16(AS5600_RAW_ANGLE_H, raw) || raw >= 4096) return false;

    angle = (raw * 360.0f) / 4096.0f - offset;
    if (angle < 0.0f) {
        angle += 360.0f;
    } else if (angle >= 360.0f) {
        angle -= 360.0f;
    }
    return true;
}

// ZASTARELO - TILT funkcionalnost ni več v uporabi
// bool AS5600::isTiltAngleReached() {
//     return tiltDetected;
// }

/**
 * @brief Preveri, ali je magnet zaznan.
 * @return true, če je status magneta veljaven.
 */
bool AS5600::isMagnetDetected() {
    // Status register: bit 5 = MD (magnet detected)
    return (magnetStatus & 0x20) != 0;
}

/**
 * @brief Prebere moč magnetnega signala.
 * @return 16-bitna vrednost magnitude.
 */
uint16_t AS5600::getMagnetStrength() {
    return readRegister16(AS5600_MAGNITUDE_H, AS5600_MAGNITUDE_L);
}

/**
 * @brief Prebere vrednost avtomatskega ojačanja.
 * @return AGC vrednost ali 0, če senzor ni prisoten.
 */
uint8_t AS5600::getAGC() {
    if (!sensorPresent) return 0;
    return readRegister8(AS5600_AGC);
}

/**
 * @brief Prebere svež statusni register magneta.
 * @return Statusni bajt ali 0, če senzor ni prisoten.
 */
uint8_t AS5600::getMagnetStatus() {
    if (!sensorPresent) return 0;
    return readRegister8(AS5600_STATUS);
}

/**
 * @brief Preveri, ali je magnet zaznan z optimalno razdaljo.
 * @return true, če je magnet prisoten in je AGC v dovoljenem območju.
 */
bool AS5600::isMagnetOptimal() {
    if (!sensorPresent) return false;
    
    // Preveri status register
    if (!(magnetStatus & 0x20)) return false;  // Magnet ni zaznan
    if (magnetStatus & 0x08) return false;      // Magnet premočen
    if (magnetStatus & 0x10) return false;      // Magnet prešibek
    
    // Preveri AGC vrednost - optimalno je okoli 64 (sredina 0-128 @ 3.3V)
    uint8_t agc = getAGC();
    // Toleranca: 48-80 (64 ± 16)
    return (agc >= 48 && agc <= 80);
}

/**
 * @brief Izpiše stanje senzorja, magneta, AGC in surovega kota.
 */
void AS5600::printStatus() {
    Serial.println("--- AS5600 STATUS ---");
    Serial.print("Prisoten: ");
    Serial.println(sensorPresent ? "DA" : "NE");
    
    if (!sensorPresent) return;
    
    Serial.print("Magnet: ");
    if (magnetStatus & 0x08) {
        Serial.println("PREMOCEN");  // MH - bit 3, magnet too strong
    } else if (magnetStatus & 0x10) {
        Serial.println("PRESIBEK");  // ML - bit 4, magnet too weak
    } else if (magnetStatus & 0x20) {
        Serial.println("OK");  // MD - bit 5, magnet detected
    } else {
        Serial.println("NI ZAZNAN");
    }
    
    uint8_t agc = getAGC();
    Serial.print("AGC: ");
    Serial.print(agc);
    Serial.print("/128 [");
    if (agc < 48) {
        Serial.print("PREMOCEN - oddaljite magnet");
    } else if (agc > 80) {
        Serial.print("PRESIBEK - priblizajte magnet");
    } else {
        Serial.print("OPTIMAL");
    }
    Serial.println("]");
    
    Serial.print("Moč signala: ");
    Serial.println(getMagnetStrength());
    
    Serial.print("Surova vrednost: ");
    Serial.print(rawAngle);
    Serial.print(" (");
    Serial.print(currentAngle, 2);
    Serial.println("°)");
    
    // ZASTARELO - TILT funkcionalnost ni več v uporabi
    // Serial.print("Tilt (<");
    // Serial.print(TILT_ANGLE_THRESHOLD, 1);
    // Serial.print("°): ");
    // Serial.println(tiltDetected ? "DA" : "NE");
    
    Serial.println("-------------------");
}
