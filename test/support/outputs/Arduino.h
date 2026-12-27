#ifndef TEST_OUTPUTS_ARDUINO_H
#define TEST_OUTPUTS_ARDUINO_H

#include "../Arduino.h"

using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define IRAM_ATTR
#define OUTPUT 1
#define LOW 0
#define HIGH 1

uint32_t micros();
void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
void ledcSetup(int channel, int frequency, int resolution);
void ledcAttachPin(int pin, int channel);
void ledcWrite(int channel, int value);

#endif
