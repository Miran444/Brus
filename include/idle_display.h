#ifndef IDLE_DISPLAY_H
#define IDLE_DISPLAY_H

#include <stdint.h>

class IdleDisplayTimer {
public:
    bool shouldBlank(uint32_t now, uint8_t page, bool idle, uint32_t timeoutMs) {
        if (page != 1 || !idle) {
            timing = false;
            return false;
        }
        if (!timing) {
            idleSince = now;
            timing = true;
        }
        return static_cast<uint32_t>(now - idleSince) >= timeoutMs;
    }

    void reset() { timing = false; }

private:
    uint32_t idleSince = 0;
    bool timing = false;
};

#endif
