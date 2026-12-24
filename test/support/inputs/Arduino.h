#ifndef TEST_INPUTS_ARDUINO_H
#define TEST_INPUTS_ARDUINO_H

#include <cstdint>
#include <sstream>
#include <string>

#define HEX 16
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
#define RISING 1
#define IRAM_ATTR
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL_ISR(mux) (void)(mux)
#define portEXIT_CRITICAL_ISR(mux) (void)(mux)
#define portENTER_CRITICAL(mux) (void)(mux)
#define portEXIT_CRITICAL(mux) (void)(mux)

using portMUX_TYPE = int;
extern unsigned long testMillis;
unsigned long millis();
void yield();
int digitalRead(int pin);
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void delayMicroseconds(int) {}
inline void noInterrupts() {}
inline void interrupts() {}
inline void attachInterruptArg(int, void (*)(void*), void*, int) {}

class TestInputLog {
public:
    std::ostringstream text;
    void print(const char* value) { text << value; }
    template <typename T> void print(T value) { text << +value; }
    template <typename T> void print(T value, int base) {
        if (base == HEX) text << std::uppercase << std::hex;
        text << +value << std::dec;
    }
    template <typename T> void println(T value) { print(value); println(); }
    void println() { text << '\n'; }
};
extern TestInputLog Serial;

#endif
