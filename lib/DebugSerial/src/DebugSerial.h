#pragma once
#include <Arduino.h>
#include <stdarg.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "DebugCore.h"

// One global instance, initialized once in setup(), for the device lifetime.
class DebugSerial final : public Print {
public:
    using Category = debugserial_detail::Category;
    struct Stats {
        uint32_t droppedBytes, droppedWrites, rejectedCommands, notifyFailures;
        size_t queuedBytes;
    };

    bool begin(const char* deviceName = "ESP32-S3 Debug");
    void enableSerial(bool enabled);
    // Mutes BLE output, clears pending BLE data; does not shut down radio.
    void enableBLE(bool enabled);
    bool connected();
    bool subscribed();
    void setCategory(Category category, bool enabled);
    void setAllCategories(bool enabled);
    Stats stats();
    void resetStats();

    using Print::write;
    size_t write(uint8_t byte) override;
    size_t write(const uint8_t* data, size_t len) override;

    void info(const char* format, ...) __attribute__((format(printf,2,3)));
    void debug(const char* format, ...) __attribute__((format(printf,2,3)));
    void sensor(const char* format, ...) __attribute__((format(printf,2,3)));
    void process(const char* format, ...) __attribute__((format(printf,2,3)));
    void warning(const char* format, ...) __attribute__((format(printf,2,3)));
    void error(const char* format, ...) __attribute__((format(printf,2,3)));

    DebugSerial(const DebugSerial&) = delete;
    DebugSerial& operator=(const DebugSerial&) = delete;
private:
    DebugSerial() = default;
    friend class DebugSerialServerCallbacks;
    friend class DebugSerialRxCallbacks;
    friend class DebugSerialTxCallbacks;
    friend DebugSerial& debugSerialInstance();
    static constexpr uint16_t NO_PEER = 0xffff;
    portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
    debugserial_detail::Ring<4096> ring_;
    debugserial_detail::Lines commands_;
    NimBLECharacteristic* tx_ = nullptr;
    bool started_ = false, serial_ = true, ble_ = true, subscribed_ = false;
    uint16_t peer_ = NO_PEER, mtu_ = 23;
    uint32_t epoch_ = 0;
    uint8_t mask_ = debugserial_detail::ALL;
    Stats counters_{};

    void clearLocked();
    void enqueueLocked(const uint8_t* data, size_t len);
    size_t output(Category cat, const uint8_t* data, size_t len);
    void formatted(Category cat, const char* fmt, va_list args);
    void handleCommand(debugserial_detail::Lines::Line& line, uint32_t epoch);
    void run();
    static void worker(void* arg);
};
extern DebugSerial& Debug;
