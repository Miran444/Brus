#ifndef TEST_HARDWARE_SERIAL_H
#define TEST_HARDWARE_SERIAL_H

#include "Arduino.h"
#include <deque>
#include <sstream>

class HardwareSerial {
public:
    explicit HardwareSerial(int) { instance = this; }
    void begin(int, int, int, int) {
        const uint8_t startup[] = {0, 0, 0, 0xff, 0xff, 0xff, 0x88, 0xff, 0xff, 0xff};
        for (uint8_t byte : startup) incoming.push_back(byte);
    }
    int available() const { return static_cast<int>(incoming.size()); }
    int peek() const { return incoming.empty() ? -1 : incoming.front(); }
    int read() {
        if (incoming.empty()) return -1;
        int value = incoming.front();
        incoming.pop_front();
        return value;
    }
    size_t readBytes(uint8_t* buffer, size_t count) {
        size_t readCount = 0;
        while (readCount < count && !incoming.empty()) buffer[readCount++] = read();
        return readCount;
    }
    void write(uint8_t value) { outgoing.push_back(static_cast<char>(value)); }
    void print(uint8_t value) { outgoing += std::to_string(value); }
    template <typename T> void print(const T& value) {
        std::ostringstream stream;
        stream << value;
        outgoing += stream.str();
    }

    static HardwareSerial* instance;
    std::deque<uint8_t> incoming;
    std::string outgoing;
};

#endif
