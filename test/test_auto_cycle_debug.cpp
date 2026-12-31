#include "auto_cycle.h"
#include "nextion.h"
#include <DebugSerial.h>
#include <cassert>
#include <string>

unsigned long testMillis = 0;
TestLog Serial;
DebugSerial Debug;
TwoWire Wire;
static float testAngle = 18.0f;
static unsigned long testRevolutions = 0;
static std::string displayStatus;
static unsigned int emergencyStops = 0;
static unsigned int resetButtonUpdates = 0;
static bool statusError = false;
static float lastAngleOffset = 0.0f;

BrusInputs::BrusInputs() {}
unsigned long BrusInputs::getRevolutions() { return testRevolutions; }
BrusOutputs::BrusOutputs() : spindleSpeed(0), spindleDir(SPINDLE_DOWN),
    spindleCommandMoving(false), knifeCylinderError(false) {}
void BrusOutputs::setGrindingMotor(bool) {}
void BrusOutputs::setKnifePusher(bool) {}
void BrusOutputs::setWaterPump(bool) {}
void BrusOutputs::moveSpindleUp(uint8_t speed) { spindleDir = SPINDLE_UP; spindleSpeed = speed; spindleCommandMoving = true; }
void BrusOutputs::moveSpindleDown(uint8_t speed) { spindleDir = SPINDLE_DOWN; spindleSpeed = speed; spindleCommandMoving = true; }
void BrusOutputs::stopSpindle() { spindleSpeed = 0; spindleCommandMoving = false; }
void BrusOutputs::slowStopSpindle() { spindleCommandMoving = false; }
void BrusOutputs::emergencyStop() { ++emergencyStops; }
AS5600::AS5600() {}
float AS5600::getCalibratedAngle(float offset) {
    lastAngleOffset = offset;
    return testAngle;
}
NextionDisplay::NextionDisplay() {}
void NextionDisplay::setStatus(const char* status) { displayStatus = status; }
void NextionDisplay::setStatusError(bool error) { statusError = error; }
void NextionDisplay::setNumber(const char*, int32_t) {}
void NextionDisplay::setText(const char*, const char*) { ++resetButtonUpdates; }
void setNumberWithLength(const char*, int32_t) {}

static size_t countMessages(const std::string& message) {
    size_t count = 0;
    for (size_t pos = 0; (pos = Serial.text.find(message, pos)) != std::string::npos;
         pos += message.size()) {
        ++count;
    }
    return count;
}

int main() {
    BrusInputs inputs;
    BrusOutputs outputs;
    AS5600 sensor;
    NextionDisplay display;
    AutoCycle cycle(&inputs, &outputs, &sensor, &display);
    cycle.start(2, 18, 5, 0, 30, true, 90, 75, 85);
    cycle.update();
    cycle.update();
    testMillis += STARTUP_DELAY_MS;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    cycle.update();
    testMillis += 51;
    testAngle = 17;
    testRevolutions = 3;
    cycle.update();

    testAngle = 5;
    testRevolutions = 100;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    cycle.update();
    testMillis += 10;
    cycle.update();
    assert(countMessages("Začetek dviga - od: ") == 1);

    testAngle = 18;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    cycle.update();
    testMillis += 51;
    testAngle = 5;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    testMillis += 75;
    cycle.update();
    assert(countMessages("Začetek dviga - od: ") == 2);

    // Ustavljen motor: brez impulza več kot SPINDLE_PULSE_TIMEOUT_MS
    testAngle = 6;
    ++testRevolutions;
    cycle.update();
    testMillis += SPINDLE_PULSE_TIMEOUT_MS;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    testMillis += 1;
    cycle.update();
    assert(cycle.getState() == CYCLE_ERROR);
    cycle.update();
    cycle.update();
    assert(displayStatus == "NAPAKA: Motor se ne vrti!");
    assert(statusError);
    assert(countMessages("[ERROR] [AutoCycle] NAPAKA: Motor se ne vrti!") == 1);
    assert(emergencyStops == 1);
    assert(resetButtonUpdates == 1);

    // Med vrtenjem velja časovna omejitev pozicioniranja
    cycle.reset();
    assert(!statusError);
    testAngle = 10;
    cycle.start(1, 18, 5, 0, 30, true, 90, 75, 85, 0, 5000, 7000);
    cycle.update();
    assert(cycle.getState() == CYCLE_MOVE_TO_START);
    cycle.update();
    for (int i = 0; i < 14; ++i) {
        testMillis += 500;
        ++testRevolutions;
        cycle.update();
        assert(cycle.getState() == CYCLE_MOVE_TO_START);
    }
    testMillis += 1;
    ++testRevolutions;
    cycle.update();
    assert(cycle.getState() == CYCLE_ERROR);
    testMillis += 100;
    cycle.update();
    cycle.update();
    assert(displayStatus == "Timeout: premik v start");
    assert(statusError);
    assert(countMessages("[ERROR] [AutoCycle] Timeout: premik v start") == 1);
    assert(emergencyStops == 2);
    assert(resetButtonUpdates == 2);

    // Ustavljen motor med pozicioniranjem
    cycle.reset();
    cycle.start(1, 18, 5, 0, 30, true, 90, 75, 85, 0, 5000, 7000);
    cycle.update();
    cycle.update();
    testMillis += SPINDLE_PULSE_TIMEOUT_MS + 1;
    cycle.update();
    assert(cycle.getState() == CYCLE_ERROR);

    // Ustavljen motor in časovna omejitev pri spustu
    cycle.reset();
    testAngle = 18;
    cycle.start(1, 18, 5, 0, 30, true, 90, 75, 85, 0, 5000, 7000);
    cycle.update();
    cycle.update();
    testMillis += STARTUP_DELAY_MS;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    cycle.update();
    for (int i = 0; i < 10; ++i) {
        testMillis += 500;
        ++testRevolutions;
        cycle.update();
        assert(cycle.getState() == CYCLE_DOWN);
    }
    testMillis += 1;
    ++testRevolutions;
    cycle.update();
    assert(cycle.getState() == CYCLE_ERROR);

    auto startCycle = [&]() {
        cycle.reset();
        testAngle = 18.0f;
        cycle.start(1, 18, 5, 0, 30, true, 90, 75, 85, 2.5f);
    };
    auto expectAngleError = [&]() {
        unsigned int previousStops = emergencyStops;
        cycle.update();
        assert(cycle.getState() == CYCLE_ERROR);
        assert(cycle.hasError());
        assert(emergencyStops == previousStops + 1);
        assert(statusError);
        assert(displayStatus == "Kot izven delovnega obmocja!");
        assert(lastAngleOffset == 2.5f);
        cycle.update();
        assert(emergencyStops == previousStops + 1);
    };

    // Meje veljajo že pri preverjanju noža in med pozicioniranjem.
    startCycle();
    testAngle = 19.01f;
    expectAngleError();
    startCycle();
    testAngle = 3.99f;
    expectAngleError();
    startCycle();
    testAngle = 10.0f;
    cycle.update();
    assert(cycle.getState() == CYCLE_MOVE_TO_START);
    testAngle = 19.01f;
    expectAngleError();

    // Preverjanje je aktivno tudi med zagonom motorjev.
    startCycle();
    cycle.update();
    assert(cycle.getState() == CYCLE_STARTING);
    testAngle = 3.99f;
    expectAngleError();

    // Mejni vrednosti sta dovoljeni, prekoračitev pa takoj ustavi cikel.
    startCycle();
    cycle.update();
    cycle.update();
    testMillis += STARTUP_DELAY_MS;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    testAngle = 19.0f;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    testAngle = 19.01f;
    expectAngleError();

    startCycle();
    cycle.update();
    cycle.update();
    testMillis += STARTUP_DELAY_MS;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    cycle.update();
    testMillis += 51;
    testAngle = 5.0f;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    testAngle = 4.0f;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    testAngle = 3.99f;
    expectAngleError();

    // Ob mehki ustavitvi ostaneta ciljna kota aktivna tudi v stanju IDLE.
    startCycle();
    outputs.moveSpindleDown(200);
    cycle.stop(true);
    testAngle = 5.1f;
    cycle.update();
    assert(outputs.isSpindleSlowingToStop());
    testAngle = 5.0f;
    cycle.update();
    assert(!outputs.isSpindleSlowingToStop());

    startCycle();
    outputs.moveSpindleUp(200);
    cycle.stop(true);
    testAngle = 17.9f;
    cycle.update();
    assert(outputs.isSpindleSlowingToStop());
    testAngle = 18.0f;
    cycle.update();
    assert(!outputs.isSpindleSlowingToStop());
}
