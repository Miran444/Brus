#ifndef TEST_DEBUG_SERIAL_H
#define TEST_DEBUG_SERIAL_H

#include <Arduino.h>
#include <cstdarg>
#include <cstdio>

class DebugSerial {
public:
    void warning(const char* format, ...) {
        va_list args;
        va_start(args, format);
        write("WARNING", format, args);
        va_end(args);
    }

    void error(const char* format, ...) {
        va_list args;
        va_start(args, format);
        write("ERROR", format, args);
        va_end(args);
    }

private:
    void write(const char* category, const char* format, va_list args) {
        char message[512];
        std::vsnprintf(message, sizeof(message), format, args);
        Serial.print("[");
        Serial.print(category);
        Serial.print("] ");
        Serial.println(message);
    }
};

extern DebugSerial Debug;
#endif
