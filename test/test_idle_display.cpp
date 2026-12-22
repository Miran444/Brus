#include <cassert>
#include <cstdint>
#include "idle_display.h"

int main() {
    constexpr uint32_t timeout = 15000;
    IdleDisplayTimer timer;

    assert(!timer.shouldBlank(100, 1, true, timeout));
    assert(!timer.shouldBlank(15099, 1, true, timeout));
    assert(timer.shouldBlank(15100, 1, true, timeout));
    assert(timer.shouldBlank(16000, 1, true, timeout));
    assert(!timer.shouldBlank(16001, 1, false, timeout));
    assert(!timer.shouldBlank(16002, 1, true, timeout));
    assert(!timer.shouldBlank(31001, 1, true, timeout));
    assert(timer.shouldBlank(31002, 1, true, timeout));

    for (uint8_t page = 0; page <= 8; ++page) {
        if (page == 1) continue;
        assert(!timer.shouldBlank(32000, page, true, timeout));
        assert(!timer.shouldBlank(62000, page, true, timeout));
    }
    assert(!timer.shouldBlank(62000, 1, true, timeout));
    assert(!timer.shouldBlank(76999, 1, true, timeout));
    assert(timer.shouldBlank(77000, 1, true, timeout));

    timer.reset();
    assert(!timer.shouldBlank(77001, 1, true, timeout));
    assert(!timer.shouldBlank(92000, 1, true, timeout));
    assert(timer.shouldBlank(92001, 1, true, timeout));

    timer.reset();
    assert(!timer.shouldBlank(UINT32_MAX - 100, 1, true, timeout));
    assert(!timer.shouldBlank(14898, 1, true, timeout));
    assert(timer.shouldBlank(14899, 1, true, timeout));
}
