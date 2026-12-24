#include "inputs.h"
#include <cassert>
#include <string>

unsigned long testMillis = 0;
TestInputLog Serial;
TwoWire Wire;
static uint16_t simulatedInputs = 0;
static int nextBit = 15;

unsigned long millis() { return testMillis; }
void yield() {}
int digitalRead(int pin) {
    if (pin == SPI_MISO) return (simulatedInputs >> nextBit--) & 1;
    return HIGH;
}
void AS5600::update() {}
float AS5600::getAngle() { return 0; }

static void sample(BrusInputs& inputs, uint16_t value) {
    simulatedInputs = value;
    nextBit = 15;
    testMillis += 100;
    inputs.update();
    assert(nextBit == -1);
    assert(inputs.getRawInputs() == value);
}

int main() {
    BrusInputs inputs;
    sample(inputs, 0xFFFF);
#if PRINT_DEBUG_INPUTS
    assert(Serial.text.str() ==
        "[INPUTS DEBUG] 16-bit: 11111111 11111111 (0xFFFF) | Spremenjeni vhodi: "
        "IN_S43_SAFETY=1, IN_S42_GOR=1, IN_S41_DOL=1, IN3 (brez preslikave)=1, "
        "IN_RESET=1, IN_S1_ROCNO=1, IN_S1_AVTOMATSKO=1, IN_START_CIKLA=1, "
        "IN_KNIFE_OUT=1, IN_KNIFE_IN=1, IN_S2_NEPREKINJEN=1, IN_S2_4_CIKLE=1, "
        "IN_S2_3_CIKLI=1, IN_S2_2_CIKLA=1, IN_S2_1_CIKEL=1, IN_USER=1\n");
#else
    assert(Serial.text.str().empty());
#endif

    Serial.text.str("");
    Serial.text.clear();
    sample(inputs, 0x7FF5);
#if PRINT_DEBUG_INPUTS
    assert(Serial.text.str() ==
        "[INPUTS DEBUG] 16-bit: 01111111 11110101 (0x7FF5) | Spremenjeni vhodi: "
        "IN_S42_GOR=0, IN3 (brez preslikave)=0, IN_USER=0\n");
#else
    assert(Serial.text.str().empty());
#endif

    Serial.text.str("");
    Serial.text.clear();
    sample(inputs, 0x7FF5);
    assert(Serial.text.str().empty());
}
