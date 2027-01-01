#include "outputs.h"
#include <DebugSerial.h>
#include "inputs.h"

/**
 * @brief Izvede funkcijo BrusOutputs.
 */
BrusOutputs::BrusOutputs() {
    grindingMotorOn = false;
    knifePusherOn = false;
    waterPumpOn = false;
    spindleSpeed = 0;
    spindleTargetSpeed = 0;
    spindleRampStartSpeed = 0;
    spindleRampStartTime = 0;
    spindleDir = SPINDLE_DOWN;
    spindleTargetDir = SPINDLE_DOWN;
    spindleMoving = false;
    spindleCommandMoving = false;
    lastSpindleSpeed = 255;  // Neveljavna vrednost da se prvi izpis zagotovo zgodi
    lastSpindleDir = SPINDLE_DOWN;
    lastSpeedControlFrequency = 0;
    speedControlHalfPeriodUs = 0;
    speedControlLastToggleUs = 0;
    speedControlPinState = false;
    speedControlActive = false;
    knifeCylinderState = KNIFE_STOPPED;
    knifeMoveStartTime = 0;
    knifeCylinderError = false;
    knifeCylinderErrorMsg = "";
    inputs = nullptr;
}

/**
 * @brief Izvede funkcijo begin.
 */
void BrusOutputs::begin() {
    // Inicializacija digitalnih izhodov za releje
    pinMode(OUT_MOTOR_KAMEN, OUTPUT);
    pinMode(OUT_VENTIL_NOZ_IN, OUTPUT);
    pinMode(OUT_VENTIL_NOZ_OUT, OUTPUT);
    
    // Inicializacija pinov za motor vretena
    pinMode(OUT_SPINDLE_DIR, OUTPUT);
    pinMode(OUT_SPINDLE_PWM, OUTPUT);
    pinMode(OUT_SPEED_CONTROL, OUTPUT);
    
    // Nastavi vse v varno stanje
    safeState();
    
    // Inicializacija PWM za motor vretena
    setupPWM();
    
    Serial.println("BrusOutputs inicializiran - vsi izhodi v varnem stanju");
}

/**
 * @brief Izvede funkcijo setupPWM.
 */
void BrusOutputs::setupPWM() {
    // Konfiguracija LEDC PWM za ESP32-S3
    ledcSetup(PWM_CHANNEL_SPINDLE, PWM_FREQUENCY, PWM_RESOLUTION);
    ledcAttachPin(OUT_SPINDLE_PWM, PWM_CHANNEL_SPINDLE);
    ledcWrite(PWM_CHANNEL_SPINDLE, 0);  // Start z 0 PWM
}

/**
 * @brief Izvede funkcijo updateSpeedControlSignal.
 */
void BrusOutputs::updateSpeedControlSignal() {
    if (spindleSpeed == 0) {
        digitalWrite(OUT_SPEED_CONTROL, LOW);
        speedControlPinState = false;
        speedControlActive = false;
        return;
    }

    uint8_t speedForMapping = spindleSpeed;
    if (speedForMapping < SPEED_CONTROL_SPEED_MIN_INPUT) {
        speedForMapping = SPEED_CONTROL_SPEED_MIN_INPUT;
    }

    const uint16_t speedRange = SPINDLE_SPEED_MAX - SPEED_CONTROL_SPEED_MIN_INPUT;
    const uint16_t freqRange = SPEED_CONTROL_FREQ_MAX - SPEED_CONTROL_FREQ_MIN;
    const uint16_t speedDelta = speedForMapping - SPEED_CONTROL_SPEED_MIN_INPUT;
    const uint16_t speedControlFrequency = SPEED_CONTROL_FREQ_MIN +
        ((speedDelta * freqRange + (speedRange / 2)) / speedRange);

    if (!speedControlActive || speedControlFrequency != lastSpeedControlFrequency || speedControlHalfPeriodUs == 0) {
        lastSpeedControlFrequency = speedControlFrequency;
        speedControlHalfPeriodUs = 1000000UL / (static_cast<uint32_t>(speedControlFrequency) * 2UL);
        speedControlLastToggleUs = micros();
        speedControlPinState = true;
        digitalWrite(OUT_SPEED_CONTROL, HIGH);
        speedControlActive = true;
        return;
    }

    const uint32_t nowUs = micros();
    if ((nowUs - speedControlLastToggleUs) >= speedControlHalfPeriodUs) {
        speedControlLastToggleUs = nowUs;
        speedControlPinState = !speedControlPinState;
        digitalWrite(OUT_SPEED_CONTROL, speedControlPinState ? HIGH : LOW);
    }
}

// ===== KONTROLA RELEJEV =====
/**
 * @brief Izvede funkcijo setGrindingMotor.
 * 
@param state Vhodni parameter funkcije setGrindingMotor.
 */
void BrusOutputs::setGrindingMotor(bool state) {
    grindingMotorOn = state;
    digitalWrite(OUT_MOTOR_KAMEN, state ? HIGH : LOW);
    
    // Črpalka se avtomatsko vključi z motorjem kamna
    setWaterPump(state);
    
#if PRINT_DEBUG_BBRUS
    if (state) {
        Serial.println(">> Motor brusnega kamna VKLOPLJEN (+ črpalka)");
    } else {
        Serial.println(">> Motor brusnega kamna IZKLOPLJEN (+ črpalka)");
    }
#endif
}


/**
 * @brief Izvede funkcijo setWaterPump.
 * 
@param state Vhodni parameter funkcije setWaterPump.
 */
void BrusOutputs::setWaterPump(bool state) {
    waterPumpOn = state;
    // Črpalka nima več fizičnega izhoda - odstranjena iz hardware-a
    
#if PRINT_DEBUG_BBRUS
    if (state) {
        Serial.println(">> Črpalka vode VKLOPLJENA (avtomatsko z motorjem)");
    } else {
        Serial.println(">> Črpalka vode IZKLOPLJENA");
    }
#endif
}

// ===== KONTROLA MOTORJA VRETENA =====
/**
 * @brief Izvede funkcijo setSpindleSpeed.
 * 
@param speed Vhodni parameter funkcije setSpindleSpeed.
 */
void BrusOutputs::setSpindleSpeed(uint8_t speed) {
    if (speed != spindleTargetSpeed) {
        spindleTargetSpeed = speed;
        spindleRampStartSpeed = spindleSpeed;
        spindleRampStartTime = millis();
    }
    spindleCommandMoving = speed > 0;
    spindleMoving = spindleCommandMoving || spindleSpeed > 0;
    updateSpeedControlSignal();
}

/**
 * @brief Izvede funkcijo setSpindleDirection.
 * 
@param dir Vhodni parameter funkcije setSpindleDirection.
 */
void BrusOutputs::setSpindleDirection(SpindleDirection dir) {
    if (dir != spindleTargetDir) {
        spindleTargetDir = dir;
        spindleRampStartSpeed = spindleSpeed;
        spindleRampStartTime = millis();
        if (spindleSpeed == 0) {
            spindleDir = dir;
            digitalWrite(OUT_SPINDLE_DIR, dir == SPINDLE_UP ? HIGH : LOW);
        }
    }
}

/**
 * @brief Izvede funkcijo updateSpindleSpeed.
 */
void BrusOutputs::updateSpindleSpeed() {
    const uint32_t now = millis();
    if (spindleSpeed == 0 && spindleDir != spindleTargetDir) {
        spindleDir = spindleTargetDir;
        digitalWrite(OUT_SPINDLE_DIR, spindleDir == SPINDLE_UP ? HIGH : LOW);
        spindleRampStartSpeed = 0;
        spindleRampStartTime = now;
    }

    const uint8_t target = spindleDir == spindleTargetDir ? spindleTargetSpeed : 0;
    uint32_t elapsed = now - spindleRampStartTime;
    if (elapsed > SPINDLE_PWM_RAMP_MS) elapsed = SPINDLE_PWM_RAMP_MS;
    const uint32_t change = elapsed * SPINDLE_SPEED_MAX / SPINDLE_PWM_RAMP_MS;
    uint8_t nextSpeed;
    if (target > spindleRampStartSpeed) {
        const uint32_t value = spindleRampStartSpeed + change;
        nextSpeed = value < target ? value : target;
    } else {
        const int32_t value = static_cast<int32_t>(spindleRampStartSpeed) - static_cast<int32_t>(change);
        nextSpeed = value > target ? value : target;
    }
    if (nextSpeed != spindleSpeed) {
        spindleSpeed = nextSpeed;
        ledcWrite(PWM_CHANNEL_SPINDLE, spindleSpeed);
    }
    spindleMoving = spindleCommandMoving || spindleSpeed > 0;
}

/**
 * @brief Izvede funkcijo moveSpindleUp.
 * 
@param speed Vhodni parameter funkcije moveSpindleUp.
 */
void BrusOutputs::moveSpindleUp(uint8_t speed) {
    spindleCommandMoving = true;
    setSpindleDirection(SPINDLE_UP);
    setSpindleSpeed(speed);
    
    // Izpiši samo ob spremembi hitrosti ali smeri
    if (speed != lastSpindleSpeed || SPINDLE_UP != lastSpindleDir) {
#if PRINT_DEBUG_SPINDLE
        Serial.print(">> Vreteno GOR, hitrost: ");
        Serial.println(speed);
#endif
        lastSpindleSpeed = speed;
        lastSpindleDir = SPINDLE_UP;
    }
}

/**
 * @brief Izvede funkcijo moveSpindleDown.
 * 
@param speed Vhodni parameter funkcije moveSpindleDown.
 */
void BrusOutputs::moveSpindleDown(uint8_t speed) {
    spindleCommandMoving = true;
    setSpindleDirection(SPINDLE_DOWN);
    setSpindleSpeed(speed);
    
    // Izpiši samo ob spremembi hitrosti ali smeri
    if (speed != lastSpindleSpeed || SPINDLE_DOWN != lastSpindleDir) {
#if PRINT_DEBUG_SPINDLE
        Serial.print(">> Vreteno DOL, hitrost: ");
        Serial.println(speed);
#endif
        lastSpindleSpeed = speed;
        lastSpindleDir = SPINDLE_DOWN;
    }
}

/**
 * @brief Izvede funkcijo stopSpindle.
 */
void BrusOutputs::stopSpindle() {
    spindleCommandMoving = false;
    spindleTargetSpeed = 0;
    spindleSpeed = 0;
    spindleRampStartSpeed = 0;
    spindleRampStartTime = millis();
    spindleTargetDir = spindleDir;
    spindleMoving = false;
    ledcWrite(PWM_CHANNEL_SPINDLE, 0);
    updateSpeedControlSignal();
    
    // Izpiši samo če se je hitrost spremenila (torej če je bilo vreteno v gibanju)
    if (lastSpindleSpeed != 0) {
#if PRINT_DEBUG_SPINDLE
        Serial.println(">> Vreteno USTAVLJENO");
#endif
        lastSpindleSpeed = 0;
    }
}

/**
 * @brief Izvede funkcijo slowStopSpindle.
 */
void BrusOutputs::slowStopSpindle() {
    setSpindleSpeed(0);
}

// ===== KONTROLA CILINDRA NOŽA =====

/**
 * @brief Izvede funkcijo setKnifePusher.
 * 
@param state Vhodni parameter funkcije setKnifePusher.
 */
void BrusOutputs::setKnifePusher(bool state) {
    knifePusherOn = state;
    
    if (state) {
#if PRINT_DEBUG_BPNEV
        Serial.println(">> Kontrola cilindra noža ZAČETA - oscilacija NOTER/VEN");
#endif
        // Resetiraj napake
        knifeCylinderError = false;
        knifeCylinderErrorMsg = "";
        // Začni z premakom noter
        moveKnifeIn();
    } else {
#if PRINT_DEBUG_BPNEV
        Serial.println(">> Kontrola cilindra noža USTAVLJENA");
#endif
        stopKnifeCylinder();
    }
}

/**
 * @brief Izvede funkcijo moveKnifeIn.
 */
void BrusOutputs::moveKnifeIn() {
    if (!inputs) return;
    
    // VARNOSTNO PREVERJANJE: Če sta obe stikali aktivirani, ne delaj ničesar (napaka)
    if (inputs->isKnifeIn() && inputs->isKnifeOut()) {
        knifeCylinderError = true;
        knifeCylinderErrorMsg = "Napaka: Obe končni stikali aktivirani!";
        stopKnifeCylinder();
        knifePusherOn = false;
        Debug.error("Cilinder: obe koncni stikali sta aktivni");
        return;
    }
    
    // Preveri če je že noter - če ja, začni premik VEN (oscilacija)
    if (inputs->isKnifeIn()) {
#if PRINT_DEBUG_BPNEV
        Serial.println("   -> Cilinder: Že na položaju NOTER, začenjam premik VEN");
#endif
        // Direktno vklopi ventil za VEN (brez rekurzivnega klica)
        digitalWrite(OUT_VENTIL_NOZ_IN, LOW);
        digitalWrite(OUT_VENTIL_NOZ_OUT, HIGH);
        knifeCylinderState = KNIFE_MOVING_OUT;
        knifeMoveStartTime = millis();
        return;
    }
    
    // Začni premik NOTER
    digitalWrite(OUT_VENTIL_NOZ_IN, HIGH);
    digitalWrite(OUT_VENTIL_NOZ_OUT, LOW);
    knifeCylinderState = KNIFE_MOVING_IN;
    knifeMoveStartTime = millis();
#if PRINT_DEBUG_BPNEV
    Serial.println("   -> Cilinder: Premikanje NOTER");
#endif
}

/**
 * @brief Izvede funkcijo moveKnifeOut.
 */
void BrusOutputs::moveKnifeOut() {
    if (!inputs) return;
    
    // VARNOSTNO PREVERJANJE: Če sta obe stikali aktivirani, ne delaj ničesar (napaka)
    if (inputs->isKnifeIn() && inputs->isKnifeOut()) {
        knifeCylinderError = true;
        knifeCylinderErrorMsg = "Napaka: Obe končni stikali aktivirani!";
        stopKnifeCylinder();
        knifePusherOn = false;
        Debug.error("Cilinder: obe koncni stikali sta aktivni");
        return;
    }
    
    // Preveri če je že ven - če ja, začni premik NOTER (oscilacija)
    if (inputs->isKnifeOut()) {
#if PRINT_DEBUG_BPNEV
        Serial.println("   -> Cilinder: Že na položaju VEN, začenjam premik NOTER");
#endif
        // Direktno vklopi ventil za NOTER (brez rekurzivnega klica)
        digitalWrite(OUT_VENTIL_NOZ_IN, HIGH);
        digitalWrite(OUT_VENTIL_NOZ_OUT, LOW);
        knifeCylinderState = KNIFE_MOVING_IN;
        knifeMoveStartTime = millis();
        return;
    }
    
    // Začni premik VEN
    digitalWrite(OUT_VENTIL_NOZ_IN, LOW);
    digitalWrite(OUT_VENTIL_NOZ_OUT, HIGH);
    knifeCylinderState = KNIFE_MOVING_OUT;
    knifeMoveStartTime = millis();
#if PRINT_DEBUG_BPNEV
    Serial.println("   -> Cilinder: Premikanje VEN");
#endif
}

/**
 * @brief Izvede funkcijo stopKnifeCylinder.
 */
void BrusOutputs::stopKnifeCylinder() {
    digitalWrite(OUT_VENTIL_NOZ_IN, LOW);
    digitalWrite(OUT_VENTIL_NOZ_OUT, LOW);
    knifeCylinderState = KNIFE_STOPPED;
    knifeMoveStartTime = 0;
#if PRINT_DEBUG_BPNEV
    Serial.println("   -> Cilinder: USTAVLJEN");
#endif
}

/**
 * @brief Izvede funkcijo update.
 */
void BrusOutputs::update() {
    updateSpindleSpeed();
    updateSpeedControlSignal();

    // Posodabljanje samo če je cilinder aktiven
    if (!knifePusherOn || !inputs) {
        return;
    }
    
    unsigned long currentTime = millis();
    
    // Preveri timeout
    if (knifeCylinderState != KNIFE_STOPPED) {
        if ((currentTime - knifeMoveStartTime) > KNIFE_SAFETY_TIMEOUT) {
            // TIMEOUT!
            knifeCylinderError = true;
            if (knifeCylinderState == KNIFE_MOVING_IN) {
                knifeCylinderErrorMsg = "Varnostni cas cilindra! (NOTER)";
            } else {
                knifeCylinderErrorMsg = "Varnostni cas cilindra! (VEN)";
            }
            stopKnifeCylinder();
            knifePusherOn = false;
            Debug.error("Cilinder: %s", knifeCylinderErrorMsg.c_str());
            return;
        }
    }
    
    // VARNOSTNO PREVERJANJE: Če sta obe stikali aktivirani, ustavi
    if (inputs->isKnifeIn() && inputs->isKnifeOut()) {
        knifeCylinderError = true;
        knifeCylinderErrorMsg = "Napaka: Obe končni stikali aktivirani!";
        stopKnifeCylinder();
        knifePusherOn = false;
        Debug.error("Cilinder: obe koncni stikali sta aktivni");
        return;
    }
    
    // Preveri stanje cilindra
    if (knifeCylinderState == KNIFE_MOVING_IN) {
        // Premaknemo se NOTER - čakamo na senzor IN
        if (inputs->isKnifeIn()) {
#if PRINT_DEBUG_BPNEV
            Serial.println("   -> Cilinder: Dosežen končni položaj NOTER");
#endif
            // Ustavi ventile in pripravi za naslednji premik
            stopKnifeCylinder();
            delay(50);  // Kratka zakasnitev za stabilizacijo
            // Takoj začni premik VEN
            moveKnifeOut();
        }
    }
    else if (knifeCylinderState == KNIFE_MOVING_OUT) {
        // Premaknemo se VEN - čakamo na senzor OUT
        if (inputs->isKnifeOut()) {
#if PRINT_DEBUG_BPNEV
            Serial.println("   -> Cilinder: Dosežen končni položaj VEN");
#endif
            // Ustavi ventile in pripravi za naslednji premik
            stopKnifeCylinder();
            delay(50);  // Kratka zakasnitev za stabilizacijo
            // Takoj začni premik NOTER
            moveKnifeIn();
        }
    }
    else if (knifeCylinderState == KNIFE_STOPPED && knifePusherOn) {
        // Če je ustavljen, ampak naj bi bil aktiven, začni oscilacijo
        // To se zgodi na začetku ali po napaki
#if PRINT_DEBUG_BPNEV
        Serial.println("   -> Cilinder: Ponovno zaganjam oscilacijo");
#endif
        moveKnifeIn();
    }
}

// ===== VARNOST =====
/**
 * @brief Izvede funkcijo emergencyStop.
 */
void BrusOutputs::emergencyStop() {
#if PRINT_DEBUG_ALARM
    Serial.println("!!! EMERGENCY STOP !!!");
#endif

    // Izklop VSEH izhodov
    setGrindingMotor(false);  // Tudi izklopi črpalko
    setKnifePusher(false);
    stopSpindle();
}

/**
 * @brief Izvede funkcijo safeState.
 */
void BrusOutputs::safeState() {
    // Varno začetno stanje ob zagonu
    digitalWrite(OUT_MOTOR_KAMEN, LOW);
    digitalWrite(OUT_VENTIL_NOZ_IN, LOW);
    digitalWrite(OUT_VENTIL_NOZ_OUT, LOW);
    digitalWrite(OUT_SPINDLE_DIR, LOW);
    digitalWrite(OUT_SPEED_CONTROL, LOW);
    
    grindingMotorOn = false;
    knifePusherOn = false;
    waterPumpOn = false;
    spindleSpeed = 0;
    spindleTargetSpeed = 0;
    spindleRampStartSpeed = 0;
    spindleRampStartTime = millis();
    spindleDir = SPINDLE_DOWN;
    spindleTargetDir = SPINDLE_DOWN;
    spindleMoving = false;
    spindleCommandMoving = false;
    speedControlHalfPeriodUs = 0;
    speedControlLastToggleUs = 0;
    speedControlPinState = false;
    speedControlActive = false;
    lastSpeedControlFrequency = 0;
    knifeCylinderState = KNIFE_STOPPED;
    knifeMoveStartTime = 0;
    knifeCylinderError = false;
    knifeCylinderErrorMsg = "";
  
    Serial.println("Varno stanje nastavljeno - vsi izhodi LOW");

}

// ===== DEBUG =====
/**
 * @brief Izvede funkcijo printOutputState.
 */
void BrusOutputs::printOutputState() {
    Serial.println("--- STANJE IZHODOV ---");
    Serial.print("Motor kamna: ");
    Serial.println(grindingMotorOn ? "ON" : "OFF");
    
    Serial.print("Ventil noža: ");
    Serial.println(knifePusherOn ? "AKTIVIRAN" : "OFF");
    
    Serial.print("Črpalka: ");
    Serial.println(waterPumpOn ? "ON" : "OFF");
    
    Serial.print("Vreteno: ");
    if (spindleMoving) {
        Serial.print(spindleDir == SPINDLE_UP ? "GOR" : "DOL");
        Serial.print(", hitrost: ");
        Serial.println(spindleSpeed);
    } else {
        Serial.println("STOP");
    }
    Serial.println("--------------------");
}
