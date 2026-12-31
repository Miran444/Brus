#include "DebugSerial.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

using namespace debugserial_detail;
namespace {
constexpr char NUS_SERVICE_UUID[] = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char NUS_RX_UUID[] = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";
constexpr char NUS_TX_UUID[] = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";
class Lock {
    portMUX_TYPE& mux;
public:
    explicit Lock(portMUX_TYPE& m): mux(m) { portENTER_CRITICAL(&mux); }
    ~Lock() { portEXIT_CRITICAL(&mux); }
};
}

DebugSerial& debugSerialInstance() { static DebugSerial instance; return instance; }
DebugSerial& Debug = debugSerialInstance();

class DebugSerialServerCallbacks final : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
        bool reject;
        {
            Lock lock(Debug.mux_);
            reject = Debug.peer_ != DebugSerial::NO_PEER;
            if (!reject) {
                Debug.clearLocked();
                Debug.peer_ = info.getConnHandle();
                Debug.mtu_ = 23;
                Debug.subscribed_ = false;
            }
        }
        if (reject) server->disconnect(info.getConnHandle());
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int) override {
        Lock lock(Debug.mux_);
        if (Debug.peer_ == info.getConnHandle()) {
            Debug.clearLocked();
            Debug.peer_ = DebugSerial::NO_PEER;
            Debug.subscribed_ = false;
            Debug.mtu_ = 23;
        }
    }
    void onMTUChange(uint16_t mtu, NimBLEConnInfo& info) override {
        Lock lock(Debug.mux_);
        if (Debug.peer_ == info.getConnHandle()) Debug.mtu_ = mtu;
    }
};

class DebugSerialTxCallbacks final : public NimBLECharacteristicCallbacks {
    void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
        const uint16_t mtu = info.getMTU();
        Lock lock(Debug.mux_);
        if (Debug.peer_ != info.getConnHandle()) return;
        const bool enabled = (value & 1u) != 0;
        if (Debug.subscribed_ != enabled) Debug.clearLocked();
        Debug.subscribed_ = enabled;
        Debug.mtu_ = mtu;
    }
};

class DebugSerialRxCallbacks final : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        const auto value = characteristic->getValue();
        Lock lock(Debug.mux_);
        if (Debug.peer_ != info.getConnHandle() || !Debug.subscribed_ || !Debug.ble_) return;
        Debug.counters_.rejectedCommands += Debug.commands_.feed(
            reinterpret_cast<const uint8_t*>(value.data()), value.size());
    }
};

bool DebugSerial::begin(const char* deviceName) {
    // Call once from setup; never share NimBLE ownership with another module.
    if (started_) return true;
    if (!deviceName || !*deviceName || strlen(deviceName)>29 || NimBLEDevice::isInitialized()) return false;
    NimBLEDevice::init(deviceName);
    if (!NimBLEDevice::isInitialized()) return false;
    NimBLEDevice::setMTU(247);
    auto* server = NimBLEDevice::createServer();
    if (!server) return false;
    server->setCallbacks(new DebugSerialServerCallbacks());
    server->advertiseOnDisconnect(true);
    auto* service = server->createService(NUS_SERVICE_UUID);
    if (!service) return false;
    tx_ = service->createCharacteristic(NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
    auto* rx = service->createCharacteristic(NUS_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    if (!tx_ || !rx) return false;
    // Process-lifetime callbacks, as is the singleton.
    static DebugSerialTxCallbacks txCb;
    static DebugSerialRxCallbacks rxCb;
    tx_->setCallbacks(&txCb);
    rx->setCallbacks(&rxCb);
    service->start(); // required in earlier 2.x; deprecated/no-op in later 2.x
    auto* adv = NimBLEDevice::getAdvertising();
    if (!adv) return false;
    adv->enableScanResponse(true);
    if (!adv->addServiceUUID(NUS_SERVICE_UUID) || !adv->setName(deviceName)) return false;
    if (!adv->start()) return false;
    if (xTaskCreate(worker, "DebugBLE", 4096, this, 1, nullptr) != pdPASS) {
        server->advertiseOnDisconnect(false);
        adv->stop();
        enableBLE(false);
        return false;
    }
    started_ = true;
    return true;
}
void DebugSerial::clearLocked() {
    ring_.clear(); commands_.clear(); ++epoch_;
}
void DebugSerial::enqueueLocked(const uint8_t* data, size_t len) {
    if (!ring_.push(data,len)) {
        counters_.droppedBytes += static_cast<uint32_t>(len);
        ++counters_.droppedWrites;
    }
}
void DebugSerial::enableSerial(bool value) { Lock lock(mux_); serial_=value; }
void DebugSerial::enableBLE(bool value) {
    Lock lock(mux_);
    if (ble_ != value) clearLocked();
    ble_=value;
}
bool DebugSerial::connected() { Lock lock(mux_); return peer_!=NO_PEER; }
bool DebugSerial::subscribed() { Lock lock(mux_); return subscribed_; }
void DebugSerial::setCategory(Category cat, bool value) {
    if (cat >= COUNT) return;
    Lock lock(mux_);
    if (value) mask_ |= 1u<<cat; else mask_ &= ~(1u<<cat);
}
void DebugSerial::setAllCategories(bool value) { Lock lock(mux_); mask_=value?ALL:0; }
DebugSerial::Stats DebugSerial::stats() {
    Lock lock(mux_);
    Stats result=counters_; result.queuedBytes=ring_.size(); return result;
}
void DebugSerial::resetStats() { Lock lock(mux_); counters_={}; }
size_t DebugSerial::write(uint8_t c) { return write(&c,1); }
size_t DebugSerial::write(const uint8_t* data, size_t len) { return output(RAW,data,len); }
size_t DebugSerial::output(Category cat, const uint8_t* data, size_t len) {
    if (!len || !data) return 0;
    bool serial;
    {
        Lock lock(mux_);
        serial=serial_;
        if (ble_ && subscribed_ && (mask_ & (1u<<cat))) enqueueLocked(data,len);
    }
    // USB Serial may block; no BLE call is made from the application task.
    if (serial) return Serial.write(data,len);
    return len; // best-effort sink; see stats() for BLE overflow
}
void DebugSerial::formatted(Category cat, const char* fmt, va_list args) {
    if (!fmt) return;
    char line[512];
    int prefix=snprintf(line,sizeof(line),"[%s] ",name(cat));
    int n=vsnprintf(line+prefix,sizeof(line)-prefix-2,fmt,args);
    if (n<0) return;
    size_t limit=sizeof(line)-3;
    size_t end=static_cast<size_t>(prefix)+static_cast<size_t>(n);
    if (end>limit) {
        end=limit;
        memcpy(line+end-3,"...",3);
    }
    line[end++]='\r'; line[end++]='\n';
    output(cat,reinterpret_cast<const uint8_t*>(line),end);
}
#define DEBUG_METHOD(method, cat) \
void DebugSerial::method(const char* fmt, ...) { \
    va_list args; va_start(args,fmt); formatted(cat,fmt,args); va_end(args); \
}
DEBUG_METHOD(info, INFO)
DEBUG_METHOD(debug, DEBUG)
DEBUG_METHOD(sensor, SENSOR)
DEBUG_METHOD(process, PROCESS)
DEBUG_METHOD(warning, WARNING)
DEBUG_METHOD(error, ERROR)
#undef DEBUG_METHOD

void DebugSerial::handleCommand(Lines::Line& line, uint32_t epoch) {
    const Command cmd=parse(line.text);
    uint8_t mask;
    Stats snapshot;
    {
        Lock lock(mux_);
        if (epoch!=epoch_ || !ble_ || !subscribed_) return;
        if (cmd.action==Action::Set) {
            if (cmd.on) mask_ |= cmd.mask; else mask_ &= ~cmd.mask;
        } else if (cmd.action==Action::ResetStats) counters_={};
        else if (cmd.action==Action::Invalid) ++counters_.rejectedCommands;
        mask=mask_; snapshot=counters_; snapshot.queuedBytes=ring_.size();
    }
    char reply[384];
    switch(cmd.action) {
        case Action::Help:
            snprintf(reply,sizeof(reply),"\r\n[CTRL] ALL|RAW|INFO|DEBUG|SENSOR|PROCESS|WARNING|ERROR ON|OFF\r\n[CTRL] HELP | STATUS | RESETSTATS\r\n"); break;
        case Action::Set:
        case Action::Status:
            snprintf(reply,sizeof(reply),"\r\n[CTRL] RAW=%s INFO=%s DEBUG=%s SENSOR=%s PROCESS=%s WARNING=%s ERROR=%s\r\n[CTRL] queued=%u droppedBytes=%lu droppedWrites=%lu rejectedCommands=%lu notifyFailures=%lu\r\n",
                mask&(1u<<RAW)?"ON":"OFF", mask&(1u<<INFO)?"ON":"OFF",mask&(1u<<DEBUG)?"ON":"OFF",
                mask&(1u<<SENSOR)?"ON":"OFF",mask&(1u<<PROCESS)?"ON":"OFF",mask&(1u<<WARNING)?"ON":"OFF",
                mask&(1u<<ERROR)?"ON":"OFF",static_cast<unsigned>(snapshot.queuedBytes),
                static_cast<unsigned long>(snapshot.droppedBytes),static_cast<unsigned long>(snapshot.droppedWrites),
                static_cast<unsigned long>(snapshot.rejectedCommands),static_cast<unsigned long>(snapshot.notifyFailures)); break;
        case Action::ResetStats:
            snprintf(reply,sizeof(reply),"\r\n[CTRL] Stats reset\r\n"); break;
        default:
            snprintf(reply,sizeof(reply),"\r\n[CTRL] Invalid command. Use HELP.\r\n"); break;
    }
    Lock lock(mux_);
    if (epoch==epoch_ && ble_ && subscribed_) enqueueLocked(reinterpret_cast<const uint8_t*>(reply),strlen(reply));
}
void DebugSerial::worker(void* arg) { static_cast<DebugSerial*>(arg)->run(); }
void DebugSerial::run() {
    uint8_t packet[244];
    for (;;) {
        Lines::Line command;
        uint32_t epoch;
        bool haveCommand;
        {
            Lock lock(mux_);
            epoch=epoch_;
            haveCommand=ble_ && subscribed_ && commands_.pop(command);
        }
        if (haveCommand) handleCommand(command,epoch);
        uint16_t peer;
        size_t n=0;
        {
            Lock lock(mux_);
            peer=peer_; epoch=epoch_;
            size_t payload=mtu_>23 ? mtu_-3 : 20;
            if (payload>sizeof(packet)) payload=sizeof(packet);
            if (ble_ && subscribed_ && peer!=NO_PEER) n=ring_.peek(packet,payload);
        }
        if (n) {
            const bool sent=tx_->notify(packet,n,peer);
            Lock lock(mux_);
            if (epoch==epoch_) {
                if (sent) ring_.consume(n);
                else ++counters_.notifyFailures;
            }
        }
        // At least one RTOS tick; never spin on a full BLE stack.
        const TickType_t pause=pdMS_TO_TICKS(5);
        vTaskDelay(pause ? pause : 1);
    }
}
