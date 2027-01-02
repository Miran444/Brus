#include "auto_cycle.h"
#include "nextion.h"
#include <DebugSerial.h>

/**
 * @brief Izvede funkcijo AutoCycle.
 * 
@param inp Vhodni parameter funkcije AutoCycle.
 * 
@param out Vhodni parameter funkcije AutoCycle.
 * 
@param sensor Vhodni parameter funkcije AutoCycle.
 * 
@param disp Vhodni parameter funkcije AutoCycle.
 */
AutoCycle::AutoCycle(BrusInputs* inp, BrusOutputs* out, AS5600* sensor, NextionDisplay* disp) {
    inputs = inp;
    outputs = out;
    angleSensor = sensor;
    display = disp;
    state = CYCLE_IDLE;
    targetCycles = 0;
    completedCycles = 0;
    continuousMode = false;
    upEntryPending = false;
    errorEntryPending = false;
    softStopPending = false;
    targetRevolutions = 0;
    startRevolutions = 0;
    errorOccurred = false;
    tiltReached = false;
    lastSpeedPercent = 255;  // Neveljavna vrednost za prvi prikaz
    angleStart = 0.0;
    angleStop = 0.0;
    calibratedMin = 0.0;
    calibratedMax = 0.0;
    speedZacetni = 90;
    speedSredina = 75;
    speedKoncni = 85;
    lastPulseCount = 0;
    lastPulseTime = 0;
    strokeStartAngle = 0.0;
    bottomAngle = 0.0;
    lastLoggedPhase = 255;
    lastSpindleLogTime = 0;
    cycleStartTime = 0;
    totalCycleTimeMs = 0;
    lastCylinderState = BrusOutputs::KNIFE_STOPPED;
    cylinderMoveTime = 0;
}

void AutoCycle::start(uint8_t cycles, float angleStart, float angleStop,
                     float calibratedMin, float calibratedMax, bool isCalibrated,
                     uint8_t speedZ, uint8_t speedS, uint8_t speedK,
                     float angleOffset, unsigned long moveTimeoutMs,
                     unsigned long positionTimeoutMs) {
    softStopPending = false;
    // Validacija: preveri ali so koti znotraj kalibriranih limitov
    if (isCalibrated && angleStart > 0.0 && angleStop > 0.0) {
        if (angleStart > calibratedMax) {
            Debug.warning("[AutoCycle] Zacetni kot %.1f presega max %.1f", angleStart, calibratedMax);
            errorMessage = "Start>Max";
            errorOccurred = true;
            enterState(CYCLE_ERROR);
            return;
        }
        if (angleStop < calibratedMin) {
            Debug.warning("[AutoCycle] Koncni kot %.1f presega min %.1f", angleStop, calibratedMin);
            errorMessage = "Stop<Min";
            errorOccurred = true;
            enterState(CYCLE_ERROR);
            return;
        }
        Serial.println("[AutoCycle] Koti preverjeni - znotraj limitov");
    } else if (!isCalibrated) {
        Debug.warning("[AutoCycle] Start brez kalibracije");
    }
    
    // Shrani parametre
    this->angleStart = angleStart;
    this->angleStop = angleStop;
    this->calibratedMin = calibratedMin;
    this->calibratedMax = calibratedMax;
    this->angleOffset = angleOffset;
    this->moveTimeoutMs = moveTimeoutMs;
    this->positionTimeoutMs = positionTimeoutMs;
    this->speedZacetni = speedZ;
    this->speedSredina = speedS;
    this->speedKoncni = speedK;
    targetCycles = cycles;
    completedCycles = 0;
    continuousMode = (cycles == 0);
    errorOccurred = false;
    tiltReached = false;
    totalCycleTimeMs = 0;
    lastCylinderState = BrusOutputs::KNIFE_STOPPED;
    
    Debug.info("[AutoCycle] START: ciklov=%u%s, zacetni kot=%.1f, koncni kot=%.1f",
               static_cast<unsigned>(cycles), continuousMode ? " (neprekinjeno)" : "",
               angleStart, angleStop);
    Serial.print("Speeds: Z=");
    Serial.print(speedZ);
    Serial.print("%, S=");
    Serial.print(speedS);
    Serial.print("%, K=");
    Serial.print(speedK);
    Serial.println("%");
    
    display->setStatus("Preverjam montažo noža...");
    enterState(CYCLE_CHECK_KNIFE);
}

// Helper funkcija za pretvorbo hitrosti iz % v PWM
/**
 * @brief Izvede funkcijo speedToPWM.
 * 
@param percent Vhodni parameter funkcije speedToPWM.
 * 
@return Rezultat izvajanja funkcije speedToPWM.
 */
uint8_t AutoCycle::speedToPWM(uint8_t percent) {
    if (percent < 50) percent = 50;
    if (percent > 100) percent = 100;
    return 128 + ((percent - 50) * 127) / 50;
}

/**
 * @brief Izvede funkcijo begin.
 */
void AutoCycle::begin() {
    reset();
    Serial.println("AutoCycle inicializiran");
}

/**
 * @brief Izvede funkcijo enterState.
 * 
@param newState Vhodni parameter funkcije enterState.
 */
void AutoCycle::enterState(CycleState newState) {
    // Napake ob validaciji v start() nastanejo iz IDLE in niso konec cikla.
    if (newState == CYCLE_ERROR && isRunning()) {
        logEnd(errorMessage.c_str());
    }
    state = newState;
    stateStartTime = millis();
    upEntryPending = (newState == CYCLE_UP);
    errorEntryPending = (newState == CYCLE_ERROR);
    lastPulseCount = inputs->getRevolutions();
    lastPulseTime = stateStartTime;
    startRevolutions = lastPulseCount;
    lastLoggedPhase = 255;
    if (newState == CYCLE_DOWN) cycleStartTime = stateStartTime;
    
    Serial.print(">>> STATE: ");
    switch(state) {
        case CYCLE_IDLE:            Serial.println("IDLE"); break;
        case CYCLE_CHECK_KNIFE:     Serial.println("CHECK_KNIFE - preveri montažo noža"); break;
        case CYCLE_MOVE_TO_START:   Serial.println("MOVE_TO_START - pomik v začetni kot"); break;
        case CYCLE_STARTING:        Serial.println("STARTING - vklop izhodov"); break;
        case CYCLE_DOWN:            Serial.println("DOWN - spuščanje vretena"); break;
        case CYCLE_UP:              Serial.println("UP - dvig vretena"); break;
        case CYCLE_COMPLETE:        Serial.println("COMPLETE"); break;
        case CYCLE_ERROR:           Serial.println("ERROR"); break;
    }
}

/**
 * @brief Izvede funkcijo motorStalled.
 * 
@return Rezultat izvajanja funkcije motorStalled.
 */
bool AutoCycle::motorStalled() {
    unsigned long revs = inputs->getRevolutions();
    if (revs != lastPulseCount) {
        lastPulseCount = revs;
        lastPulseTime = millis();
        return false;
    }
    // Med zagonom z majhnim PWM impulz S45 lahko se ni prisoten.
    if (millis() - stateStartTime < SPINDLE_PWM_RAMP_MS) {
        lastPulseTime = millis();
        return false;
    }
    return millis() - lastPulseTime > SPINDLE_PULSE_TIMEOUT_MS;
}

// ===== BLUETOOTH DIAGNOSTIKA =====
// Izpiše ob spremembi faze, sicer na PROCESS_LOG_INTERVAL_MS. Faza 0 = pomik v start.
void AutoCycle::logSpindle(uint8_t phase, uint8_t pwm, float angle) {
#if PRINT_DEBUG_SPINDLE_PROCESS
    if (phase == lastLoggedPhase && millis() - lastSpindleLogTime < PROCESS_LOG_INTERVAL_MS) {
        return;
    }
    lastLoggedPhase = phase;
    lastSpindleLogTime = millis();
    Debug.process("[Vreteno] %s faza=%u pwm=%u kot=%.1f impulzi=%lu",
                  outputs->getSpindleDirection() == SPINDLE_UP ? "GOR" : "DOL",
                  static_cast<unsigned>(phase), static_cast<unsigned>(pwm), angle,
                  inputs->getRevolutions() - startRevolutions);
#endif
}

void AutoCycle::logStrokeEnd(const char* name, float angle, float angleRange) {
    unsigned long revs = inputs->getRevolutions() - startRevolutions;
    Debug.process("[Vreteno] %s koncan: kot %.1f -> %.1f, impulzi=%lu, %.1f obr/st, cas=%lu ms",
                  name, strokeStartAngle, angle, revs,
                  angleRange > 0.0f ? revs / angleRange : 0.0f,
                  millis() - stateStartTime);
}

void AutoCycle::logCylinder() {
    BrusOutputs::KnifeCylinderState current = outputs->getKnifeCylinderState();
    if (current == lastCylinderState) return;

    const char* name = current == BrusOutputs::KNIFE_MOVING_IN ? "premik NOTER" :
                       current == BrusOutputs::KNIFE_MOVING_OUT ? "premik VEN" : "ustavljen";
    if (lastCylinderState == BrusOutputs::KNIFE_STOPPED) {
        Debug.info("[Cilinder] %s", name);
    } else {
        Debug.info("[Cilinder] %s, %s: %lu ms", name,
                      lastCylinderState == BrusOutputs::KNIFE_MOVING_IN ? "NOTER" : "VEN",
                      millis() - cylinderMoveTime);
    }
    lastCylinderState = current;
    cylinderMoveTime = millis();
}

void AutoCycle::logEnd(const char* reason) {
    Debug.info("[AutoCycle] KONEC (%s): izvedenih ciklov=%u/%u%s, skupni cas ciklov=%.1f s",
               reason, static_cast<unsigned>(completedCycles), static_cast<unsigned>(targetCycles),
               continuousMode ? " (neprekinjeno)" : "", totalCycleTimeMs / 1000.0f);
}

/**
 * @brief Izvede funkcijo checkStopping.
 */
void AutoCycle::checkStopping() {
    if (softStopPending && outputs->isSpindleSlowingToStop()) {
        float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
        if ((outputs->getSpindleDirection() == SPINDLE_UP && currentAngle >= angleStart) ||
            (outputs->getSpindleDirection() == SPINDLE_DOWN && currentAngle <= angleStop)) {
            outputs->stopSpindle();
        }
    } else {
        softStopPending = false;
    }
}

/**
 * @brief Izvede funkcijo update.
 */
void AutoCycle::update() {
    checkStopping();
    if (state != CYCLE_IDLE && state != CYCLE_ERROR) {
        float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
        if (currentAngle < angleStop - 1.0f || currentAngle > angleStart + 1.0f) {
            errorMessage = "Kot izven delovnega obmocja!";
            errorOccurred = true;
            outputs->emergencyStop();
            enterState(CYCLE_ERROR);
            processStateError(true);
            return;
        }
        logCylinder();
    }

    // State machine
    switch(state) {
        case CYCLE_IDLE:
            processStateIdle();
            break;
        case CYCLE_CHECK_KNIFE:
            processStateCheckKnife();
            break;
        case CYCLE_MOVE_TO_START:
            processStateMoveToStart();
            break;
        case CYCLE_STARTING:
            processStateStarting();
            break;
        case CYCLE_DOWN:
            processStateDown();
            break;
        case CYCLE_UP:
            processStateUp();
            break;
        case CYCLE_COMPLETE:
            processStateComplete();
            break;
        case CYCLE_ERROR:
            processStateError();
            break;
    }
}

// ===== STATE: IDLE =====
/**
 * @brief Izvede funkcijo processStateIdle.
 */
void AutoCycle::processStateIdle() {
    // Čaka na start ukaz
    // (začne se preko start() funkcije)
}

// ===== STATE: CHECK_KNIFE =====
/**
 * @brief Izvede funkcijo processStateCheckKnife.
 */
void AutoCycle::processStateCheckKnife() {
    // Preveri ali je nož montiran in naslonjen na brusni kamen
    float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
    
    Serial.print("[CHECK_KNIFE] Trenutni kot: ");
    Serial.print(currentAngle);
    Serial.println("°");
    
    // Preveri ali je kot med minAngle in maxAngle
    if (currentAngle < calibratedMin || currentAngle > calibratedMax) {
        errorMessage = "Noz ni montiran!";
        errorOccurred = true;
        display->setStatus("NAPAKA: Montiraj nož!");
        enterState(CYCLE_ERROR);
        return;
    }
    
    Serial.println("[CHECK_KNIFE] OK - Nož je montiran");
    
    // Če je kot že blizu startAngle, pojdi direktno na STARTING
    if (abs(currentAngle - angleStart) < KNIFE_MOUNT_TOLERANCE) {
        Serial.println("[CHECK_KNIFE] Že v začetnem položaju");
        display->setStatus("Pripravljam motorje...");
        enterState(CYCLE_STARTING);
    } else {
        // Pomik v začetni kot
        display->setStatus("Pozicioniram vreteno...");
        enterState(CYCLE_MOVE_TO_START);
    }
}

// ===== STATE: MOVE_TO_START =====
/**
 * @brief Izvede funkcijo processStateMoveToStart.
 */
void AutoCycle::processStateMoveToStart() {
    float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
    
    // Prvi entry - začni premik (samo enkrat)
    static bool firstEntry = true;
    if (millis() - stateStartTime < 50) {
        if (firstEntry) {
            Debug.info("[Vreteno] Pozicioniranje: kot %.1f -> %.1f", currentAngle, angleStart);
            
            // Določi smer
            if (currentAngle < angleStart) {
                outputs->moveSpindleUp(150);  // Srednja hitrost za pozicioniranje
            } else {
                outputs->moveSpindleDown(150);
            }
            firstEntry = false;
        }
        return;
    }
    firstEntry = true;  // Reset za naslednji vstop
    
    // Preveri ali smo dosegli cilj
    if (abs(currentAngle - angleStart) < MOVE_TO_START_TOLERANCE) {
        outputs->stopSpindle();
        Debug.process("[Vreteno] Dosezen zacetni kot: %.1f", currentAngle);
        display->setStatus("Pripravljam motorje...");
        enterState(CYCLE_STARTING);
    } else {
        logSpindle(0, 150, currentAngle);
    }
    
    if (motorStalled()) {
        outputs->stopSpindle();
        errorMessage = "NAPAKA: Motor se ne vrti!";
        errorOccurred = true;
        enterState(CYCLE_ERROR);
        return;
    }
    
    // Varnostni timeout iz referenčnega hoda
    if (millis() - stateStartTime > positionTimeoutMs) {
        outputs->stopSpindle();
        errorMessage = "Timeout: premik v start";
        errorOccurred = true;
        enterState(CYCLE_ERROR);
    }
}

// ===== STATE: STARTING =====
/**
 * @brief Izvede funkcijo processStateStarting.
 */
void AutoCycle::processStateStarting() {
    // Prvi entry - vklopi ventil noža (samo enkrat)
    static bool firstEntry = true;
    if (millis() - stateStartTime < 50) {
        if (firstEntry) {
            Serial.println("[STARTING] Vklop OUT_VENTIL_NOZ");
            outputs->setKnifePusher(true);
            firstEntry = false;
        }
        return;
    }
    firstEntry = true;  // Reset za naslednji vstop
    
    // Po 2 sekundah vklopi motor kamna
    if (millis() - stateStartTime >= STARTUP_DELAY_MS) {
        Serial.println("[STARTING] Vklop OUT_MOTOR_KAMEN");
        outputs->setGrindingMotor(true);
        
        // Začni s spustom vretena
        Serial.println("[STARTING] Začetek pomika vretena DOL");
        char msg[50];
        sprintf(msg, "CIKEL %d: Brusenje...", completedCycles + 1);
        display->setStatus(msg);
        enterState(CYCLE_DOWN);
    }
}

// ===== STATE: DOWN =====
/**
 * @brief Izvede funkcijo processStateDown.
 */
void AutoCycle::processStateDown() {
    // PREVERI NAPAKO CILINDRA - ustavi cikel ob napaki
    if (outputs->hasKnifeCylinderError()) {
        outputs->stopSpindle();
        errorMessage = outputs->getKnifeCylinderError();
        errorOccurred = true;  // KRITIČNO: Nastavi flag za ERROR stanje!
        enterState(CYCLE_ERROR);
        return;
    }
    
    float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
    unsigned long currentRevs = inputs->getRevolutions();
    
    // Prvi entry v stanje - določi fazo glede na trenutni kot (samo enkrat)
    static bool firstEntry = true;
    if (millis() - stateStartTime < 50) {
        if (firstEntry) {
            startRevolutions = currentRevs;
            
            strokeStartAngle = currentAngle;
            Debug.process("[Vreteno] Zacetek spusta - cikel %u, kot: %.1f",
                          static_cast<unsigned>(completedCycles + 1), currentAngle);
            firstEntry = false;
        }
        return;
    }
    firstEntry = true;  // Reset za naslednji vstop
    
    // FAZA 1: Od angleStart do (angleStart - 2°)
    // Hitro brusenje začetnega dela
    if (currentAngle > (angleStart - 2.0)) {
        uint8_t pwm = speedToPWM(speedZacetni);
        outputs->moveSpindleDown(pwm);
        logSpindle(1, pwm, currentAngle);
        
        // Status na display - Faza 1
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {  // Posodobi vsakih 0.5s
            char msg[50];
            sprintf(msg, "Faza: Spust 1/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedZacetni != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedZacetni);
                lastSpeedPercent = speedZacetni;
            }
            lastDisplayUpdate = millis();
        }
    }
    // FAZA 2: Od (angleStart - 2°) do (angleStop + 2°)
    // Glavno brusenje s srednjo hitrostjo
    else if (currentAngle > (angleStop + 2.0)) {
        uint8_t pwm = speedToPWM(speedSredina);
        outputs->moveSpindleDown(pwm);
        logSpindle(2, pwm, currentAngle);
        
        // Status na display - Faza 2
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {
            char msg[50];
            sprintf(msg, "Faza: Spust 2/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedSredina != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedSredina);
                lastSpeedPercent = speedSredina;
            }
            lastDisplayUpdate = millis();
        }
    }
    // FAZA 3: Od (angleStop + 2°) do angleStop
    // Končno brusenje
    else if (currentAngle > angleStop) {
        uint8_t pwm = speedToPWM(speedKoncni);
        outputs->moveSpindleDown(pwm);
        logSpindle(3, pwm, currentAngle);
        
        // Status na display - Faza 3
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {
            char msg[50];
            sprintf(msg, "Faza: Spust 3/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedKoncni != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedKoncni);
                lastSpeedPercent = speedKoncni;
            }
            lastDisplayUpdate = millis();
        }
    }
    // Dosežen angleStop - konec spusta
    else {
        outputs->stopSpindle();
        bottomAngle = currentAngle;
        logStrokeEnd("Spust", currentAngle, angleStart - currentAngle);
        
        display->setStatus("Vračam v start...");
        delay(100);  // Kratka pavza
        enterState(CYCLE_UP);
        return;
    }
    
    // Varnost - preveri minimalni kot
    if (currentAngle < calibratedMin) {
        errorOccurred = true;
        errorMessage = "ALARM: Presezen min. kot";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
        return;
    }
    
    if (motorStalled()) {
        errorOccurred = true;
        errorMessage = "NAPAKA: Motor se ne vrti!";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
        return;
    }
    
    // Varnost - timeout iz referenčnega hoda
    if (millis() - stateStartTime > moveTimeoutMs) {
        errorOccurred = true;
        errorMessage = "TIMEOUT: Vreteno ni dosegelo cilja!";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
    }
}

// ===== STATE: UP =====
/**
 * @brief Izvede funkcijo processStateUp.
 */
void AutoCycle::processStateUp() {
    // PREVERI NAPAKO CILINDRA - ustavi cikel ob napaki
    if (outputs->hasKnifeCylinderError()) {
        outputs->stopSpindle();
        errorMessage = outputs->getKnifeCylinderError();
        errorOccurred = true;  // KRITIČNO: Nastavi flag za ERROR stanje!
        enterState(CYCLE_ERROR);
        return;
    }
    
    float currentAngle = angleSensor->getCalibratedAngle(angleOffset);
    unsigned long currentRevs = inputs->getRevolutions();
    
    // Prvi entry - začni dvig
    if (upEntryPending) {
        upEntryPending = false;
        startRevolutions = currentRevs;
        
        strokeStartAngle = currentAngle;
        Debug.process("[Vreteno] Zacetek dviga - od: %.1f do: %.1f", currentAngle, angleStart);
    }
    
    // FAZA 1 (Obrnjena od DOWN): Od angleStop do (angleStop + 2.0°)
    // Končno brusenje - hitro
    if (currentAngle < (angleStop + 2.0)) {
        uint8_t pwm = speedToPWM(speedKoncni);
        outputs->moveSpindleUp(pwm);
        logSpindle(1, pwm, currentAngle);
        
        // Status na display - Faza 1
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {
            char msg[50];
            sprintf(msg, "Faza: Dvig 1/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedKoncni != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedKoncni);
                lastSpeedPercent = speedKoncni;
            }
            lastDisplayUpdate = millis();
        }
    }
    // FAZA 2: Od (angleStop + 2.0°) do (angleStart - 2.0°)
    // Glavno območje - srednja hitrost
    else if (currentAngle < (angleStart - 2.0)) {
        uint8_t pwm = speedToPWM(speedSredina);
        outputs->moveSpindleUp(pwm);
        logSpindle(2, pwm, currentAngle);
        
        // Status na display - Faza 2
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {
            char msg[50];
            sprintf(msg, "Faza: Dvig 2/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedSredina != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedSredina);
                lastSpeedPercent = speedSredina;
            }
            lastDisplayUpdate = millis();
        }
    }
    // FAZA 3: Od (angleStart - 2.0°) do angleStart
    // Začetno območje - hitro
    else if (currentAngle < angleStart) {
        uint8_t pwm = speedToPWM(speedZacetni);
        outputs->moveSpindleUp(pwm);
        logSpindle(3, pwm, currentAngle);
        
        // Status na display - Faza 3
        static unsigned long lastDisplayUpdate = 0;
        if (millis() - lastDisplayUpdate > 500) {
            char msg[50];
            sprintf(msg, "Faza: Dvig 3/3");
            display->setStatus(msg);
            // Prikaži hitrost samo ob spremembi
            if (speedZacetni != lastSpeedPercent) {
                setNumberWithLength("nSpeed", speedZacetni);
                lastSpeedPercent = speedZacetni;
            }
            lastDisplayUpdate = millis();
        }
    }
    // Dosežen angleStart - konec dviga
    else if (currentAngle >= angleStart) {
        outputs->stopSpindle();
        logStrokeEnd("Dvig", currentAngle, currentAngle - angleStop);
        
        // Povečaj števec izvedenih ciklov
        completedCycles++;
        unsigned long cycleTimeMs = millis() - cycleStartTime;
        totalCycleTimeMs += cycleTimeMs;
        
        // S2 se je lahko med ciklom spremenil. CYCLES_NONE (vmesni položaj) ohrani prejšnjo nastavitev.
        S2Cycles s2 = inputs->getS2Cycles();
        if (s2 != CYCLES_NONE) {
            continuousMode = (s2 == CYCLES_CONTINUOUS);
            targetCycles = continuousMode ? 0 : static_cast<uint8_t>(s2);
        }
        
        const char* mode = continuousMode ? " (neprekinjeno)" : "";
        // if (completedCycles == 1) {
        //     Debug.info("[AutoCycle] Cikel %u/%u%s koncan: zacetni kot=%.1f, koncni kot=%.1f",
        //                static_cast<unsigned>(completedCycles), static_cast<unsigned>(targetCycles),
        //                mode, currentAngle, bottomAngle);
        // } else {
            Debug.info("[AutoCycle] Cikel %u/%u%s koncan: trajanje=%.1f s",
                       static_cast<unsigned>(completedCycles), static_cast<unsigned>(targetCycles),
                       mode, cycleTimeMs / 1000.0f);
        // }
        
        // Preveri ali moramo nadaljevati
        if (continuousMode || completedCycles < targetCycles) {
            // Nadaljuj z novim ciklom
            delay(500); // Kratka pavza med cikli
            enterState(CYCLE_DOWN);
        } else {
            // Vsi cikli končani
            enterState(CYCLE_COMPLETE);
        }
        return;
    }
    
    // Varnost - preveri maksimalni kot
    if (currentAngle > calibratedMax) {
        errorOccurred = true;
        errorMessage = "ALARM: Presežen max. kot";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
        return;
    }
    
    if (motorStalled()) {
        errorOccurred = true;
        errorMessage = "NAPAKA: Motor se ne vrti!";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
        return;
    }
    
    // Varnost - timeout iz referenčnega hoda
    if (millis() - stateStartTime > moveTimeoutMs) {
        errorOccurred = true;
        errorMessage = "TIMEOUT: Vreteno ni doseglo cilja!";
        outputs->stopSpindle();
        enterState(CYCLE_ERROR);
    }
}

// ===== STATE: COMPLETE =====
/**
 * @brief Izvede funkcijo processStateComplete.
 */
void AutoCycle::processStateComplete() {
    // Cikel končan - izklop izhodov
    outputs->setGrindingMotor(false);
    outputs->setWaterPump(false);
    outputs->setKnifePusher(false);
    outputs->stopSpindle();
    
    logEnd("zakljuceno");
    
    // Status na display
    char msg[50];
    sprintf(msg, "KONČANO - %d ciklov", completedCycles);
    display->setStatus(msg);
    
    // Nazaj v IDLE
    enterState(CYCLE_IDLE);
}

// ===== STATE: ERROR =====
/**
 * @brief Izvede funkcijo processStateError.
 * 
@param outputsAlreadyStopped Vhodni parameter funkcije processStateError.
 */
void AutoCycle::processStateError(bool outputsAlreadyStopped) {
    // Napaka - emergency stop
    if (errorEntryPending) {
        errorEntryPending = false;
        if (!outputsAlreadyStopped) {
            outputs->emergencyStop();
        }
        
        if (!(outputs->hasKnifeCylinderError() &&
              errorMessage == outputs->getKnifeCylinderError().c_str()) &&
            !(errorMessage == "Start>Max") && !(errorMessage == "Stop<Min")) {
            if (errorMessage == "Kot izven delovnega obmocja!") {
                Debug.error("[AutoCycle] %s Kot: %.1f", errorMessage.c_str(),
                            angleSensor->getCalibratedAngle(angleOffset));
            } else {
                Debug.error("[AutoCycle] %s", errorMessage.c_str());
            }
        }
        
        // Status na display
        display->setStatusError(true);
        display->setStatus(errorMessage.c_str());
        
        // Gumb bStart naj prikazuje "RESET"
        display->setText("bStart", "RESET");
    }
    
    // Ostani v ERROR stanju dokler uporabnik ne pritisne RESET (bStart)
}

// ===== KONTROLA =====
// Stara verzija start(uint8_t) je odstranjena - nova verzija je na začetku datoteke (linija 16)
// startContinuous() je odstranjen - uporabi start(0, ...) za neprekinjeni cikel

/**
 * @brief Izvede funkcijo stop.
 * 
@param slowly Vhodni parameter funkcije stop.
 */
void AutoCycle::stop(bool slowly) {
    Serial.println("Ustavitev avtomatskega cikla");
    // stop() se kliče tudi, ko cikel ne teče (alarmi, preklop načina).
    if (isRunning()) {
        logEnd("ustavljeno");
    }
    
    if (slowly) {
        outputs->slowStopSpindle();
        softStopPending = outputs->isSpindleSlowingToStop();
    } else {
        outputs->stopSpindle();
        softStopPending = false;
    }
    outputs->setGrindingMotor(false);
    outputs->setWaterPump(false);
    outputs->setKnifePusher(false);
    
    enterState(CYCLE_IDLE);
}

/**
 * @brief Izvede funkcijo reset.
 */
void AutoCycle::reset() {
    if (errorOccurred) {
        display->setStatusError(false);
    }
    state = CYCLE_IDLE;
    targetCycles = 0;
    completedCycles = 0;
    continuousMode = false;
    upEntryPending = false;
    errorEntryPending = false;
    softStopPending = false;
    targetRevolutions = 0;
    startRevolutions = 0;
    errorOccurred = false;
    errorMessage = "";
    tiltReached = false;
}

// ===== DEBUG =====
/**
 * @brief Izvede funkcijo printStatus.
 */
void AutoCycle::printStatus() {
    Serial.print("Cycle State: ");
    switch(state) {
        case CYCLE_IDLE:        Serial.print("IDLE"); break;
        case CYCLE_STARTING:    Serial.print("STARTING"); break;
        case CYCLE_DOWN:        Serial.print("DOWN"); break;
        case CYCLE_UP:          Serial.print("UP"); break;
        case CYCLE_COMPLETE:    Serial.print("COMPLETE"); break;
        case CYCLE_ERROR:       Serial.print("ERROR"); break;
    }
    
    Serial.print(" | Cycles: ");
    Serial.print(completedCycles);
    Serial.print("/");
    if (continuousMode) {
        Serial.print("0");
    } else {
        Serial.print(targetCycles);
    }
    
    if (targetRevolutions > 0) {
        Serial.print(" | Target Rev: ");
        Serial.print(targetRevolutions);
    }
    
    Serial.println();
}
