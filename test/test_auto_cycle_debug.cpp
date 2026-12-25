#include "auto_cycle.h"
#include "nextion.h"
#include <cassert>
#include <string>

unsigned long testMillis = 0;
TestLog Serial;
TwoWire Wire;
static float testAngle = 18.0f;
static unsigned long testRevolutions = 0;
static std::string displayStatus;

BrusInputs::BrusInputs() {}
unsigned long BrusInputs::getRevolutions() { return testRevolutions; }
BrusOutputs::BrusOutputs() : knifeCylinderError(false) {}
void BrusOutputs::setGrindingMotor(bool) {}
void BrusOutputs::setKnifePusher(bool) {}
void BrusOutputs::setWaterPump(bool) {}
void BrusOutputs::moveSpindleUp(uint8_t) {}
void BrusOutputs::moveSpindleDown(uint8_t) {}
void BrusOutputs::stopSpindle() {}
void BrusOutputs::emergencyStop() {}
AS5600::AS5600() {}
float AS5600::getCalibratedAngle(float) { return testAngle; }
NextionDisplay::NextionDisplay() {}
void NextionDisplay::setStatus(const char* status) { displayStatus = status; }
void NextionDisplay::setNumber(const char*, int32_t) {}
void NextionDisplay::setText(const char*, const char*) {}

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
    cycle.start(2, 18, 5, 0, 30, true, 90, 75, 85, 8.4f);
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
    assert(countMessages("OPOZORILO: Prehiter spust!") == 1);
    assert(displayStatus == "OPOZORILO: Prehiter spust!");
    testAngle = 16;
    testRevolutions = 16;
    cycle.update();
    assert(countMessages("OPOZORILO: Počasen spust!") == 1);
    testAngle = 15;
    testRevolutions = 24;
    cycle.update();
    assert(countMessages("OPOZORILO: Prehiter spust!") == 1);
    assert(countMessages("OPOZORILO: Počasen spust!") == 1);

    testAngle = 5;
    testRevolutions = 100;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    cycle.update();
    testMillis += 10;
    testAngle = 5.5f;
    testRevolutions = 106;
    cycle.update();
    testMillis += 10;
    testAngle = 6;
    testRevolutions = 113;
    cycle.update();
    assert(countMessages("Začetek dviga - od: ") == 1);
    assert(countMessages("OPOZORILO: Počasen dvig!") == 1);
    testAngle = 7;
    testRevolutions = 116;
    cycle.update();
    assert(countMessages("OPOZORILO: Prehiter dvig!") == 1);
    assert(displayStatus == "OPOZORILO: Prehiter dvig!");

    testAngle = 18;
    testRevolutions = 220;
    cycle.update();
    assert(cycle.getState() == CYCLE_DOWN);
    cycle.update();
    testMillis += 51;
    testAngle = 5;
    testRevolutions = 320;
    cycle.update();
    assert(cycle.getState() == CYCLE_UP);
    testMillis += 75;
    cycle.update();
    assert(countMessages("Začetek dviga - od: ") == 2);
    testAngle = 6;
    testRevolutions = 333;
    cycle.update();
    assert(countMessages("OPOZORILO: Počasen dvig!") == 2);
}
