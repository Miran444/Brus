#ifndef TEST_ARDUINO_H
#define TEST_ARDUINO_H

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#define HEX 16
#define SERIAL_8N1 0

extern unsigned long testMillis;
inline unsigned long millis() { return testMillis; }
inline void delay(unsigned long ms) { testMillis += ms; }
inline void yield() { ++testMillis; }

class String {
public:
    String() = default;
    String(const char* value) : value_(value) {}
    String(const std::string& value) : value_(value) {}
    String(int value) : value_(std::to_string(value)) {}
    String(unsigned int value) : value_(std::to_string(value)) {}

    String& operator+=(char value) { value_ += value; return *this; }
    bool operator==(const char* value) const { return value_ == value; }
    bool operator!=(const String& value) const { return value_ != value.value_; }
    bool startsWith(const char* value) const { return value_.find(value) == 0; }
    bool endsWith(const char* value) const {
        std::string suffix(value);
        return value_.size() >= suffix.size() &&
            value_.compare(value_.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    size_t length() const { return value_.size(); }
    int indexOf(const char* value, size_t from = 0) const {
        size_t pos = value_.find(value, from);
        return pos == std::string::npos ? -1 : static_cast<int>(pos);
    }
    String substring(size_t start) const { return value_.substr(start); }
    String substring(size_t start, size_t end) const { return value_.substr(start, end - start); }
    void trim() {
        size_t first = value_.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            value_.clear();
        } else {
            value_ = value_.substr(first, value_.find_last_not_of(" \t\r\n") - first + 1);
        }
    }
    int toInt() const { return std::atoi(value_.c_str()); }
    const char* c_str() const { return value_.c_str(); }

    friend String operator+(const String& left, const String& right) {
        return left.value_ + right.value_;
    }

private:
    std::string value_;
};

class TestLog {
public:
    std::string text;
    void print(const char* value) { text += value; }
    void print(const String& value) { text += value.c_str(); }
    template <typename T> void print(const T&) {}
    template <typename T> void print(const T&, int) {}
    template <typename T> void println(const T& value) { print(value); println(); }
    template <typename T> void println(const T&, int) {}
    void println() { text += '\n'; }
};
extern TestLog Serial;

#endif
