#include "outputs.h"
#include "inputs.h"
#include <DebugSerial.h>
#include <cassert>

unsigned long testMillis = 0;
TestLog Serial;
DebugSerial Debug;
TwoWire Wire;
static int pwm = 0;
static int direction = LOW;

uint32_t micros() { return static_cast<uint32_t>(testMillis * 1000); }
void pinMode(int, int) {}
void digitalWrite(int pin, int value) {
    if (pin == OUT_SPINDLE_DIR) direction = value;
}
void ledcSetup(int, int, int) {}
void ledcAttachPin(int, int) {}
void ledcWrite(int, int value) { pwm = value; }
bool BrusInputs::isKnifeIn() { return false; }
bool BrusInputs::isKnifeOut() { return false; }

int main() {
    BrusOutputs outputs;
    outputs.begin();
    outputs.moveSpindleDown(255);
    assert(outputs.isSpindleMoving() && pwm == 0);
    testMillis = 500;
    outputs.update();
    assert(pwm == 127);
    outputs.moveSpindleDown(255);
    testMillis = 1000;
    outputs.update();
    assert(pwm == 255);

    outputs.moveSpindleDown(128);
    testMillis = 1250;
    outputs.update();
    assert(pwm == 192);
    outputs.moveSpindleDown(200);
    testMillis = 1282;
    outputs.update();
    assert(pwm == 200);

    outputs.moveSpindleUp(255);
    testMillis = 1782;
    outputs.update();
    assert(pwm == 73 && direction == LOW);
    testMillis = 2067;
    outputs.update();
    assert(pwm == 0 && direction == LOW);
    outputs.update();
    assert(direction == HIGH && pwm == 0);
    testMillis = 2567;
    outputs.update();
    assert(pwm == 127);

    outputs.slowStopSpindle();
    testMillis = 2817;
    outputs.update();
    assert(pwm == 64 && outputs.isSpindleSlowingToStop());
    testMillis = 3069;
    outputs.update();
    assert(pwm == 0 && !outputs.isSpindleMoving());

    outputs.moveSpindleDown(255);
    testMillis = 3569;
    outputs.update();
    assert(pwm == 127);
    outputs.emergencyStop();
    assert(pwm == 0 && !outputs.isSpindleMoving());
    testMillis = 4569;
    outputs.update();
    assert(pwm == 0);

    outputs.moveSpindleDown(255);
    testMillis = 5069;
    outputs.update();
    outputs.stopSpindle();
    assert(pwm == 0 && !outputs.isSpindleMoving());

    // Ukaz za ustavitev ne sme najprej povisati zastarelega PWM.
    outputs.moveSpindleDown(255);
    testMillis += 500;
    outputs.slowStopSpindle();
    assert(pwm == 0 && !outputs.isSpindleMoving());
    outputs.update();
    assert(pwm == 0);

    // Casovna razlika mora delovati tudi ob prelivu 32-bitnega millis().
    testMillis = 0xffffff00UL;
    outputs.moveSpindleDown(255);
    testMillis += 500;
    outputs.update();
    assert(pwm == 127);
    testMillis += 500;
    outputs.update();
    assert(pwm == 255);
}
