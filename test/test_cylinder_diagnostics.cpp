#include "outputs.h"
#include "inputs.h"
#include <DebugSerial.h>
#include <cassert>

unsigned long testMillis = 0;
TestLog Serial;
DebugSerial Debug;
TwoWire Wire;
static bool knifeIn = false;
static bool knifeOut = false;

BrusInputs::BrusInputs() {}
bool BrusInputs::isKnifeIn() { return knifeIn; }
bool BrusInputs::isKnifeOut() { return knifeOut; }
uint32_t micros() { return static_cast<uint32_t>(testMillis * 1000); }
void pinMode(int, int) {}
void digitalWrite(int, int) {}
void ledcSetup(int, int, int) {}
void ledcAttachPin(int, int) {}
void ledcWrite(int, int) {}

int main() {
    BrusInputs inputs;
    BrusOutputs outputs;
    outputs.begin();
    outputs.setInputs(&inputs);
    Serial.text.clear();

    knifeIn = knifeOut = true;
    outputs.setKnifePusher(true);
    assert(outputs.hasKnifeCylinderError() && !outputs.isKnifePusherOn());
    assert(Serial.text.find("[ERROR] Cilinder: obe koncni stikali sta aktivni") != std::string::npos);
    const std::string first = Serial.text;
    outputs.update();
    outputs.update();
    assert(Serial.text == first);

    knifeIn = knifeOut = false;
    outputs.setKnifePusher(true);
    assert(!outputs.hasKnifeCylinderError());
    testMillis += 10001;
    outputs.update();
    assert(outputs.hasKnifeCylinderError() && !outputs.isKnifePusherOn());
    assert(Serial.text.find("[ERROR] Cilinder: Varnostni cas cilindra! (NOTER)") != std::string::npos);
    const std::string second = Serial.text;
    outputs.update();
    assert(Serial.text == second);
}
