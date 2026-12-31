#include "nextion.h"
#include <DebugSerial.h>
#include <cassert>
#include <vector>

unsigned long testMillis = 0;
TestLog Serial;
DebugSerial Debug;
HardwareSerial* HardwareSerial::instance = nullptr;

static std::vector<int> pages;
static NextionDisplay* activeDisplay;

static void onString(const String& event) {
    if (event.startsWith("PAGE:")) {
        int page = event.substring(5).toInt();
        pages.push_back(page);
        activeDisplay->setCurrentPage(static_cast<uint8_t>(page));
    }
}

static void append(const std::vector<uint8_t>& data) {
    for (uint8_t byte : data) HardwareSerial::instance->incoming.push_back(byte);
}

static std::vector<uint8_t> page(uint8_t id) {
    return {'#', 'P', 'A', 'G', 'E', ':', id, 0xff, 0xff, 0xff};
}

int main() {
    NextionDisplay display;
    activeDisplay = &display;
    display.begin();
    display.onString(onString);

    append({0, 0, 0, 0xff, 0xff, 0xff, 0x88, 0xff, 0xff, 0xff});
    append(page(0));
    append(page(1));
    display.update(millis());
    assert(display.wasStartupDetected());
    assert(pages.empty());
    display.update(millis());
    assert(pages.empty());
    display.clearStartupFlag();
    display.update(millis());
    assert((pages == std::vector<int>{0, 1}));

    pages.clear();
    Serial.text.clear();
    append(page(2));
    display.update(millis());
    assert((pages == std::vector<int>{2}));
#if PRINT_DEBUG_EVENTS
    assert(Serial.text.find("[NEXTION] Unified event: 'PAGE:'") != std::string::npos);
#else
    assert(Serial.text.find("[NEXTION] Unified event: '") == std::string::npos);
#endif

    pages.clear();
    append({0, 0xff, 0xff, 0xff});
    append(page(1));
    for (int i = 0; i < 3 && pages.empty(); ++i) display.update(millis());
    assert((pages == std::vector<int>{1}));
    assert(!display.wasStartupDetected());

    pages.clear();
    for (uint8_t byte : page(3)) {
        append({byte});
        unsigned long before = millis();
        display.update(millis());
        assert(millis() - before < 100);
    }
    assert((pages == std::vector<int>{3}));
    HardwareSerial::instance->outgoing.clear();
    display.setStatusError(true);
    display.setStatusError(false);
    assert(HardwareSerial::instance->outgoing ==
           std::string("tStatus_pg3.pco=63488\xff\xff\xff"
                       "tStatus_pg3.pco=0\xff\xff\xff"));

    display.setCurrentPage(2);
    HardwareSerial::instance->outgoing.clear();
    display.setStatusError(true);
    assert(HardwareSerial::instance->outgoing.empty());
    display.setCurrentPage(3);

    pages.clear();
    const std::vector<uint8_t> startup = {0, 0, 0, 0xff, 0xff, 0xff, 0x88, 0xff, 0xff, 0xff};
    for (uint8_t byte : startup) {
        append({byte});
        display.update(millis());
    }
    assert(display.wasStartupDetected());
    display.clearStartupFlag();
    append(page(1));
    display.update(millis());
    assert((pages == std::vector<int>{1}));

    pages.clear();
    append({'#', 'P', 'A'});
    display.update(millis());
    display.discardPartialEvent();
    append(startup);
    append(page(1));
    display.update(millis());
    assert(display.wasStartupDetected());
    display.clearStartupFlag();
    display.update(millis());
    assert((pages == std::vector<int>{1}));

    pages.clear();
    append({'#', 'P', 'A'});
    display.update(millis());
    append(page(1));
    for (int i = 0; i < 2 && pages.empty(); ++i) display.update(millis());
    assert((pages == std::vector<int>{1}));

    pages.clear();
    append({'#', 'P'});
    display.update(millis());
    testMillis += 1000;
    display.update(millis());
    append(page(1));
    display.update(millis());
    assert((pages == std::vector<int>{1}));

    pages.clear();
    display.showPage(2);
    assert(display.isPageChangePending());
    HardwareSerial::instance->outgoing.clear();
    display.setStatusError(true);
    assert(HardwareSerial::instance->outgoing.empty());
    append(startup);
    append(page(1));
    display.update(millis());
    assert(display.wasStartupDetected());
    assert(!display.isPageChangePending());
    display.clearStartupFlag();
    display.update(millis());
    assert((pages == std::vector<int>{1}));

    display.resetStatistics();
    Serial.text.clear();
    append({0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33});
    for (int i = 0; i < 10; ++i) display.update(millis());
    const std::string healthMessage = "[WARNING] [NEXTION] Povecano stevilo napak:";
    size_t warning = Serial.text.find(healthMessage);
    assert(warning != std::string::npos);
    testMillis += 30000;
    display.update(millis());
    assert(Serial.text.find(healthMessage, warning + 1) == std::string::npos);

    display.resetStatistics();
    Serial.text.clear();
    append({0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33});
    for (int i = 0; i < 10; ++i) display.update(millis());
    assert(Serial.text.find(healthMessage) != std::string::npos);
}
