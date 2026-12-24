#ifndef TEST_INPUTS_WIRE_H
#define TEST_INPUTS_WIRE_H

class TwoWire {
public:
    void begin(int, int) {}
    void setClock(int) {}
};
extern TwoWire Wire;

#endif
