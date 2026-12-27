#ifndef OUTPUTS_H
#define OUTPUTS_H

#include <Arduino.h>
#include "config.h"

// Forward deklaracija
class BrusInputs;

class BrusOutputs {
public:
    // Enumeracija za stanje cilindra noža (public za getter)
    enum KnifeCylinderState {
        KNIFE_STOPPED = 0,       // Cilinder miren
        KNIFE_MOVING_IN = 1,     // Premikanje NOTER
        KNIFE_MOVING_OUT = 2     // Premikanje VEN
    };

private:
    // Stanje izhodov
    bool grindingMotorOn;
    bool knifePusherOn;
    bool waterPumpOn;
    
    // Motor vretena
    uint8_t spindleSpeed;        // 0-255
    uint8_t spindleTargetSpeed;
    uint8_t spindleRampStartSpeed;
    uint32_t spindleRampStartTime;
    SpindleDirection spindleDir;
    SpindleDirection spindleTargetDir;
    bool spindleMoving;
    bool spindleCommandMoving;
    
    // Cache za izpis vretena (preverjanje sprememb)
    uint8_t lastSpindleSpeed;
    SpindleDirection lastSpindleDir;
    uint16_t lastSpeedControlFrequency;
    uint32_t speedControlHalfPeriodUs;
    uint32_t speedControlLastToggleUs;
    bool speedControlPinState;
    bool speedControlActive;
    
    // Kontrola cilindra noža
    KnifeCylinderState knifeCylinderState;
    unsigned long knifeMoveStartTime;
    const unsigned long KNIFE_SAFETY_TIMEOUT = 10000; // 10 sekund
    bool knifeCylinderError;
    String knifeCylinderErrorMsg;
    BrusInputs* inputs;  // Pointer na inputs za branje senzorjev
    
    // PWM setup
    void setupPWM();
    void updateSpindleSpeed();
    void updateSpeedControlSignal();
    
    // Privatne funkcije za cilinder
    void moveKnifeIn();
    void moveKnifeOut();
    void stopKnifeCylinder();
    
public:
    BrusOutputs();
    void begin();
    void setInputs(BrusInputs* inputsPtr) { inputs = inputsPtr; }
    void update();  // Periodično posodabljanje stanja cilindra
    
    // ===== KONTROLA RELEJEV =====
    void setGrindingMotor(bool state);   // Trifazni motor brusnega kamna (+ črpalka)
    void setKnifePusher(bool state);     // Pnevmatski ventil za nož (začne/ustavi oscilacijo)
    void setWaterPump(bool state);       // Črpalka vode
    
    bool isGrindingMotorOn() { return grindingMotorOn; }
    bool isKnifePusherOn() { return knifePusherOn; }
    bool isWaterPumpOn() { return waterPumpOn; }
    bool hasKnifeCylinderError() { return knifeCylinderError; }
    String getKnifeCylinderError() { return knifeCylinderErrorMsg; }
    
    // Getter za stanje cilindra
    KnifeCylinderState getKnifeCylinderState() { return knifeCylinderState; }
    
    // ===== KONTROLA MOTORJA VRETENA (MD13S) =====
    void setSpindleSpeed(uint8_t speed); // 0-255
    void setSpindleDirection(SpindleDirection dir);
    void moveSpindleUp(uint8_t speed = SPINDLE_SPEED_MEDIUM);
    void moveSpindleDown(uint8_t speed = SPINDLE_SPEED_MEDIUM);
    void stopSpindle();
    void slowStopSpindle();
    
    uint8_t getSpindleSpeed() { return spindleSpeed; }
    SpindleDirection getSpindleDirection() { return spindleDir; }
    bool isSpindleMoving() { return spindleMoving; }
    bool isSpindleCommandMoving() { return spindleCommandMoving; }
    bool isSpindleSlowingToStop() { return !spindleCommandMoving && spindleSpeed > 0; }
    
    // ===== VARNOST =====
    void emergencyStop();        // Izklop vseh izhodov
    void safeState();            // Varno stanje (npr. ob zagonu)
    
    // ===== DEBUG =====
    void printOutputState();
};

#endif // OUTPUTS_H
