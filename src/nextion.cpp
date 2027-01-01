#include "nextion.h"
#include <DebugSerial.h>

/**
 * @brief Izvede funkcijo NextionDisplay.
 */
NextionDisplay::NextionDisplay() {
    serial = nullptr;
    currentPage = 0;  // Začetna stran
    
    // Inicializacija bufferjev
    lastMode = "";
    lastCycles = 0;
    lastCompletedCycles = 0;
    lastAngle = -999.0;
    lastStatus = "";
    lastBrusState = false;
    lastPnevState = false;
    lastSpindleMoving = false;
    lastSpindleSpeed = 255;
    lastAngleStart = -999.0;
    lastAngleStop = -999.0;
    
    // Callback funkcije
    touchCallback = nullptr;
    pageCallback = nullptr;
    stringCallback = nullptr;
    numericCallback = nullptr;
    
    // Buffer management
    rxBufferIndex = 0;
    lastRxTime = 0;
    errorCount = 0;
    eventsProcessed = 0;
    
    startupBytesMatched = 0;
    
    // Startup detection
    startupDetected = false;
    displayReady = false;  // Display še ni pripravljen
    backlightEnabled = true;
    backlightUpdatePending = false;
    pageChangePending = false;
    requestedPage = 0;
    inFlightPage = 0;
    pageRequestTime = 0;
    pageTimeoutReported = false;
    healthWarningReported = false;
}

/**
 * @brief Izvede funkcijo begin.
 */
void NextionDisplay::begin() {
    // Inicializacija UART2 za Nextion
    serial = new HardwareSerial(2);
    serial->begin(NEXTION_BAUD, SERIAL_8N1, NEXTION_RX, NEXTION_TX);
    
    delay(500); // Počakaj da se Nextion inicializira
    
    // Počisti buffer
    clearBuffer();
    
    Serial.println("[NEXTION] Inicializiran na UART2");
    Serial.print("[NEXTION] Baud: ");
    Serial.println(NEXTION_BAUD);
    
    // Reset Nextion display
    // POMEMBNO: Pošlji direktno brez displayReady preverjanja (je še false)
#if PRINT_DEBUG_NEX
    Serial.println("[NEXTION] Pošiljam reset ukaz...");
#endif
    serial->print("rest");
    serial->write(0xFF);
    serial->write(0xFF);
    serial->write(0xFF);
    
    // Počakaj na startup sekvenco: printh 00 00 00 ff ff ff 88 ff ff ff (10 bytov)
    Serial.println("[NEXTION] Čakam na startup sekvenco (10B)...");
    unsigned long timeout = millis() + 3000;  // 3 sekunde timeout
    bool startupReceived = false;
    
    while (millis() < timeout) {
        if (serial->available() >= 10) {
            uint8_t buf[10];
            serial->readBytes(buf, 10);
            
            // Preveri startup sekvenco
            if (buf[0] == 0x00 && buf[1] == 0x00 && buf[2] == 0x00 &&
                buf[3] == 0xFF && buf[4] == 0xFF && buf[5] == 0xFF &&
                buf[6] == 0x88 && buf[7] == 0xFF && buf[8] == 0xFF && buf[9] == 0xFF) {
                Serial.println("[NEXTION] ✓ Startup sekvenca prejeta (10B)");
                startupReceived = true;
                break;
            } else {
                Debug.warning("[NEXTION] Nepricakovani zagonski podatki");
            }
        }
        delay(10);
    }
    
    if (!startupReceived) {
        Debug.warning("[NEXTION] Startup sekvenca (10B) ni prejeta");
        errorCount++;
    } else {
        Serial.println("[NEXTION] ✓ Startup uspešen");
    }
    
    // PAGE eventi se obdelujejo preko callback sistema v handleStringData()
    // Ne čakamo tukaj - pustimo da event handler prevzame nadzor
    
    resetStatistics();
    
    Serial.println("[NEXTION] ═══════════════════════════════");
    Serial.print("[NEXTION] Inicializacija ");
    Serial.println(startupReceived ? "USPEŠNA ✓" : "NEUSPEŠNA ✗");
    Serial.println("[NEXTION] PAGE eventi preko callback sistema");
    Serial.println("[NEXTION] ═══════════════════════════════");
    
    // Display je pripravljen šele po prvem PAGE eventu
    displayReady = false;
}

/**
 * @brief Izvede funkcijo waitForStartup.
 */
void NextionDisplay::waitForStartup() {
    // Ta funkcija se uporablja po povrnitvi napajanja ko display
    // že sam pošlje startup sekvenco - NE pošiljamo reset ukaza!
    
    // POMEMBNO: Če serial še ni inicializiran, ga inicializiraj
    if (serial == nullptr) {
        serial = new HardwareSerial(2);
        serial->begin(NEXTION_BAUD, SERIAL_8N1, NEXTION_RX, NEXTION_TX);
        delay(100);  // Počakaj da se UART stabilizira
        Serial.println("[NEXTION] UART2 inicializiran");
    }
    
    Serial.println("[NEXTION] Čakam na startup sekvenco displaya...");
    
    // Počisti buffer
    clearBuffer();
    
    // Počakaj na startup sekvenco v bufferju (max 3 sekunde)
    unsigned long timeout = millis() + 3000;
    bool startupReceived = false;
    
    while (millis() < timeout) {
        if (serial->available() >= 10) {
            uint8_t buf[10];
            serial->readBytes(buf, 10);
            
            // Preveri startup sekvenco
            if (buf[0] == 0x00 && buf[1] == 0x00 && buf[2] == 0x00 &&
                buf[3] == 0xFF && buf[4] == 0xFF && buf[5] == 0xFF &&
                buf[6] == 0x88 && buf[7] == 0xFF && buf[8] == 0xFF && buf[9] == 0xFF) {
                Serial.println("[NEXTION] ✓ Startup sekvenca prejeta (10B)");
                startupReceived = true;
                break;
            } else {
                Debug.warning("[NEXTION] Nepricakovani zagonski podatki");
            }
        }
        delay(10);
    }
    
    if (!startupReceived) {
        Debug.warning("[NEXTION] Startup sekvenca (10B) ni prejeta");
        errorCount++;
    }
    
    // Resetiraj statistiko
    resetStatistics();
    
    Serial.println("[NEXTION] ═══════════════════════════════");
    Serial.print("[NEXTION] Re-inicializacija po povrnitvi napajanja ");
    Serial.println(startupReceived ? "USPEŠNA ✓" : "NEUSPEŠNA ✗");
    Serial.println("[NEXTION] Čakam na PAGE eventi...");
    Serial.println("[NEXTION] ═══════════════════════════════");
    
    // Display še ni pripravljen - čakamo na PAGE event
    displayReady = false;
}

/**
 * @brief Izvede funkcijo sendCommand.
 * 
@param cmd Vhodni parameter funkcije sendCommand.
 */
void NextionDisplay::sendCommand(const char* cmd) {
    if (!canSendPageData()) {
        return;
    }
#if PRINT_DEBUG_NEX
    Serial.print("[NX_comm ->] ");
    Serial.println(cmd);
#endif
    serial->print(cmd);
    endCommand();
}

/**
 * @brief Izvede funkcijo setBacklightEnabled.
 * 
@param enabled Vhodni parameter funkcije setBacklightEnabled.
 */
void NextionDisplay::setBacklightEnabled(bool enabled) {
    if (backlightEnabled != enabled) {
        backlightEnabled = enabled;
        backlightUpdatePending = true;
    }
    applyBacklight();
}

/**
 * @brief Izvede funkcijo applyBacklight.
 */
void NextionDisplay::applyBacklight() {
    if (canSendPageData() && backlightUpdatePending) {
        sendCommand(backlightEnabled ? "dim=dims" : "dim=0");
        backlightUpdatePending = false;
    }
}

/**
 * @brief Izvede funkcijo endCommand.
 */
void NextionDisplay::endCommand() {
    // Nextion protokol zahteva 3x 0xFF na koncu vsake komande
    serial->write(0xFF);
    serial->write(0xFF);
    serial->write(0xFF);
}

// ===== BUFFER MANAGEMENT =====

/**
 * @brief Izvede funkcijo clearBuffer.
 */
void NextionDisplay::clearBuffer() {
    while (serial->available()) {
        serial->read();
        yield();
    }
    rxBufferIndex = 0;
    startupBytesMatched = 0;
}

/**
 * @brief Izvede funkcijo discardPartialEvent.
 */
void NextionDisplay::discardPartialEvent() {
    if (rxBufferIndex > 0 || startupBytesMatched > 0) {
        Debug.warning("[NEXTION] Nepopoln dogodek ob izpadu napajanja zavrzen");
        rxBufferIndex = 0;
        startupBytesMatched = 0;
    }
}

// ===== EVENT PROCESSING =====

/**
 * @brief Izvede funkcijo detectStartupSequence.
 * 
@return Rezultat izvajanja funkcije detectStartupSequence.
 */
bool NextionDisplay::detectStartupSequence() {
    static const uint8_t startup[] = {0, 0, 0, 0xff, 0xff, 0xff, 0x88, 0xff, 0xff, 0xff};
    while (serial->available()) {
        if (serial->peek() != startup[startupBytesMatched]) {
            Debug.warning("[NEXTION] Nepopolno zagonsko zaporedje ali neveljaven ukaz 0x00");
            startupBytesMatched = 0;
            errorCount++;
            return false;
        }
        serial->read();
        lastRxTime = millis();
        if (++startupBytesMatched == sizeof(startup)) {
            startupBytesMatched = 0;
            Serial.println("[NEXTION] ✓ Startup sekvenca zaznana (10B)");
            startupDetected = true;
            return true;
        }
    }
    return false;
}

/**
 * @brief Izvede funkcijo handleStartupSequence.
 */
void NextionDisplay::handleStartupSequence() {
    // Display se je ponovno zagnal (npr. po povrnitvi napajanja)
    // Display je že sam na page0 (intro stran) - NI POTREBNO pošiljati showPage(0)
    
    // Resetiraj statistiko
    resetStatistics();
    
    // Resetiraj bufferirane vrednosti da se ponovno pošljejo
    lastMode = "";
    lastCycles = 0;
    lastCompletedCycles = 0;
    lastAngle = -999.0;
    lastStatus = "";
    lastBrusState = false;
    lastPnevState = false;
    lastSpindleMoving = false;
    lastSpindleSpeed = 255;
    lastAngleStart = -999.0;
    lastAngleStop = -999.0;
    
    currentPage = 0;  // Display je na page0 (intro)
    
    // Display še ni pripravljen za ukaze - čakamo na PAGE event
    displayReady = false;
    backlightUpdatePending = !backlightEnabled;
    pageChangePending = false;
    
    Serial.println("[NEXTION] ✓ Re-inicializacija končana");
    Serial.println("[NEXTION] Čakam na prvi PAGE event...");
    
    // NE kličemo pageCallback(0) - display bo sam poslal PAGE event
    // ko bo pripravljen in preklopil na naslednjo stran
}

/**
 * @brief Izvede funkcijo readEvent.
 * 
@return Rezultat izvajanja funkcije readEvent.
 */
bool NextionDisplay::readEvent() {
    if (!serial->available()) {
        return false;
    }

    if (rxBufferIndex > 0) {
        return processUnifiedEvent();
    }

    if (startupBytesMatched > 0 || serial->peek() == 0x00) {
        if (detectStartupSequence()) {
            handleStartupSequence();
            return true;
        }
        return false;
    }
    
    // Preberi tip dogodka
    uint8_t eventType = serial->peek();
    
    // Terminator (0xFF) - počisti
    if (eventType == 0xFF) {
        serial->read();
        return false;
    }
    
    // Invalid instruction (0x1A) - napaka: poslali smo neveljaven ukaz
    if (eventType == NEXTION_EVENT_INVALID_INSTRUCTION) {
        if (serial->available() < 4) {
            return false;
        }
        serial->read();  // Počisti event type
        // Preberi še terminatorje (0xFF 0xFF 0xFF)
        if (serial->available() >= 3) {
            serial->read();
            serial->read();
            serial->read();
        }
        Debug.warning("[NEXTION] Neveljavna spremenljivka ali atribut (0x1A)");
        errorCount++;
        return false;
    }
    
    // Nov unified protokol: začetek z 0x23 ("#")
    if (eventType == 0x23) {
        return processUnifiedEvent();
    }

    if (((eventType == NEXTION_EVENT_TOUCH_PRESS || eventType == NEXTION_EVENT_TOUCH_RELEASE) &&
         serial->available() < 7) ||
        (eventType == NEXTION_EVENT_NUMERIC && serial->available() < 8)) {
        return false;
    }
    
    // Stari Nextion protokol (za backward compatibility)
    return processEvent(eventType);
}

/**
 * @brief Izvede funkcijo processUnifiedEvent.
 * 
@return Rezultat izvajanja funkcije processUnifiedEvent.
 */
bool NextionDisplay::processUnifiedEvent() {
    while (serial->available()) {
        if (rxBufferIndex > 0 &&
            (serial->peek() == '#' || serial->peek() == 0x00) &&
/**
 * @brief Izvede funkcijo memchr.
 * 
@param rxBuffer Vhodni parameter funkcije memchr.
 * 
@param nullptr Vhodni parameter funkcije memchr.
 */
            memchr(rxBuffer, ':', rxBufferIndex) == nullptr) {
            Debug.warning("[NEXTION] Prekinjeno ime unified dogodka");
            rxBufferIndex = 0;
            errorCount++;
            return false;
        }
        uint8_t c = serial->read();
        rxBuffer[rxBufferIndex++] = c;
        lastRxTime = millis();
        if (rxBufferIndex >= 3 && rxBuffer[rxBufferIndex - 1] == 0xff &&
            rxBuffer[rxBufferIndex - 2] == 0xff && rxBuffer[rxBufferIndex - 3] == 0xff) {
            break;
        }
        if (rxBufferIndex == sizeof(rxBuffer) - 1) {
            Debug.warning("[NEXTION] Predolg unified dogodek");
            rxBufferIndex = 0;
            errorCount++;
            return false;
        }
    }

    if (rxBufferIndex < 3 || rxBuffer[rxBufferIndex - 1] != 0xff ||
        rxBuffer[rxBufferIndex - 2] != 0xff || rxBuffer[rxBufferIndex - 3] != 0xff) {
        return false;
    }

    uint8_t end = rxBufferIndex - 3;
    uint8_t pos = 1;
    String eventName = "";
    while (pos < end && rxBuffer[pos] != ':') {
        eventName += static_cast<char>(rxBuffer[pos++]);
    }
    if (pos == end || end - pos - 1 > 4) {
        Debug.warning("[NEXTION] Neveljaven unified dogodek");
        rxBufferIndex = 0;
        errorCount++;
        return false;
    }
    eventName += ':';
    ++pos;
    uint8_t valueBytes[4] = {0, 0, 0, 0};
    int valueCount = 0;
    while (pos < end) {
        valueBytes[valueCount++] = rxBuffer[pos++];
    }
    rxBufferIndex = 0;
    
#if PRINT_DEBUG_EVENTS
    // Debug izpis
    Serial.print("[NEXTION] Unified event: '");
    Serial.print(eventName);
    Serial.print("' value bytes: ");
    for (int i = 0; i < valueCount; i++) {
        Serial.print("0x");
        if (valueBytes[i] < 0x10) Serial.print("0");
        Serial.print(valueBytes[i], HEX);
        Serial.print(" ");
    }
    Serial.println();
#endif
    
    // Procesiranje glede na ime eventa
    eventsProcessed++;
    
    if (eventName == "PAGE:") {
        // PAGE event - vrednost je številka strani (1 byte)
        if (valueCount >= 1) {
            uint8_t pageId = valueBytes[0];
            Serial.print("[NEXTION] PAGE event: ");
            Serial.println(pageId);

            if (pageChangePending) {
                if (pageId != inFlightPage) {
                    Debug.warning("[NEXTION] Nepricakovana potrditev strani %u; pricakovana %u",
                                  static_cast<unsigned>(pageId), static_cast<unsigned>(inFlightPage));
                    return true;
                }
                if (requestedPage != inFlightPage) {
                    sendPageRequest(requestedPage);
                    return true;
                }
                pageChangePending = false;
            }
            lastStatus = "";
            
            // Display je pripravljen za ukaze šele po prvem PAGE eventu
            if (!displayReady) {
                displayReady = true;
                Serial.println("[NEXTION] ✓ Display pripravljen za ukaze");
            }
            applyBacklight();
            
            // Pošlji SAMO kot string (ne pageCallback) da se ne kliče 2x
            // handleStringData že vsebuje logiko za PAGE eventi
            String pageData = "PAGE:" + String(pageId);
            if (stringCallback) {
                stringCallback(pageData);
            }
            return true;
        }
    }
    else if (eventName == "PRESS:") {
        // Touch press - vrednost je component ID (1 byte)
        if (valueCount >= 1) {
            uint8_t componentId = valueBytes[0];
            Serial.print("[NEXTION] Touch PRESS: component ");
            Serial.println(componentId);
            
            if (touchCallback) {
                touchCallback(currentPage, componentId, true);
            }
            return true;
        }
    }
    else if (eventName == "RELEASE:") {
        // Touch release - vrednost je component ID (1 byte)
        if (valueCount >= 1) {
            uint8_t componentId = valueBytes[0];
            Serial.print("[NEXTION] Touch RELEASE: component ");
            Serial.println(componentId);
            
            if (touchCallback) {
                touchCallback(currentPage, componentId, false);
            }
            return true;
        }
    }
    else if (eventName.startsWith("ID") && eventName.endsWith(":")) {
        // Slider/Number event - format: "IDxx:" vrednost (1-4 byte)
        String idStr = eventName.substring(2, eventName.length() - 1);  // Dobi številko med "ID" in ":"
        
        // Sestavi vrednost (little-endian če več bytev)
        int32_t value = 0;
        for (int i = 0; i < valueCount && i < 4; i++) {
            value |= ((int32_t)valueBytes[i]) << (i * 8);
        }
        
        Serial.print("[NEXTION] Slider/Value event ID");
        Serial.print(idStr);
        Serial.print(": ");
        Serial.println(value);
        
        // Pošlji kot string v obstoječ format "IDxx:value"
        String data = "ID" + idStr + ":" + String(value);
        if (stringCallback) {
            stringCallback(data);
        }
        return true;
    }
    else if (eventName == "DIR:") {
        // DIR checkbox event (pgMagCal - page8)
        if (valueCount >= 1) {
            uint8_t dirValue = valueBytes[0];
            Serial.print("[NEXTION] DIR event: ");
            Serial.println(dirValue);
            
            // Pošlji kot string "DIR:x"
            String data = "DIR:" + String(dirValue);
            if (stringCallback) {
                stringCallback(data);
            }
            return true;
        }
    }
    else {
        Debug.warning("[NEXTION] Neznan unified dogodek: %s", eventName.c_str());
    }
    
    return false;
}

/**
 * @brief Izvede funkcijo processEvent.
 * 
@param eventType Vhodni parameter funkcije processEvent.
 * 
@return Rezultat izvajanja funkcije processEvent.
 */
bool NextionDisplay::processEvent(uint8_t eventType) {
    bool success = false;
    
    switch (eventType) {
        case NEXTION_EVENT_TOUCH_PRESS:
        case NEXTION_EVENT_TOUCH_RELEASE: {
            NextionTouchEvent event;
            if (readTouchEventData(event)) {
                eventsProcessed++;
                if (touchCallback) {
                    touchCallback(event.pageId, event.componentId, event.isPress);
                }
                success = true;
            }
            break;
        }
        
        case NEXTION_EVENT_STRING: {
            String data;
            if (readStringEventData(data)) {
                eventsProcessed++;
                if (stringCallback) {
                    stringCallback(data);
                }
                success = true;
            }
            break;
        }
        
        case NEXTION_EVENT_NUMERIC: {
            int32_t value;
            if (readNumericEventData(value)) {
                eventsProcessed++;
                if (numericCallback) {
                    numericCallback(value);
                }
                success = true;
            }
            break;
        }
        
        default:
            // Neznan tip dogodka
            Debug.warning("[NEXTION] Neznan tip dogodka: 0x%02X", static_cast<unsigned>(eventType));
            serial->read();  // Počisti prvi byte
            errorCount++;
            return false;
    }
    
    if (!success && eventType != 0xFF) {
        errorCount++;
        // A malformed event must not discard a following PAGE confirmation.
    }
    
    return success;
}

/**
 * @brief Izvede funkcijo readTouchEventData.
 * 
@param event Vhodni parameter funkcije readTouchEventData.
 * 
@return Rezultat izvajanja funkcije readTouchEventData.
 */
bool NextionDisplay::readTouchEventData(NextionTouchEvent& event) {
    // Format: 0x65/0x66 [PageID] [ComponentID] [Event] 0xFF 0xFF 0xFF
    if (serial->available() < 7) {
        return false;
    }
    
    uint8_t buffer[7];
    if (serial->readBytes(buffer, 7) != 7) {
        return false;
    }
    
    // Validacija
    if (buffer[4] != 0xFF || buffer[5] != 0xFF || buffer[6] != 0xFF) {
        Debug.warning("[NEXTION] Neveljaven zakljucek touch dogodka");
        return false;
    }
    
    event.pageId = buffer[1];
    event.componentId = buffer[2];
    event.isPress = (buffer[0] == NEXTION_EVENT_TOUCH_PRESS);
    
    Serial.print("[NEXTION] Touch ");
    Serial.print(event.isPress ? "Press" : "Release");
    Serial.print(" - Page: ");
    Serial.print(event.pageId);
    Serial.print(", Component: ");
    Serial.println(event.componentId);
    
    return true;
}

/**
 * @brief Izvede funkcijo readStringEventData.
 * 
@param data Vhodni parameter funkcije readStringEventData.
 * 
@return Rezultat izvajanja funkcije readStringEventData.
 */
bool NextionDisplay::readStringEventData(String& data) {
    // Format: 0x70 [ASCII data...] 0xFF 0xFF 0xFF
    serial->read();  // Počisti 0x70
    
    data = "";
    unsigned long timeout = millis() + 1000;
    int ffCount = 0;
    
    while (millis() < timeout) {
        if (serial->available()) {
            uint8_t c = serial->read();
            
            if (c == 0xFF) {
                ffCount++;
                if (ffCount >= 3) {
                    break;
                }
            } else {
                ffCount = 0;
                data += (char)c;
            }
        }
        yield();
    }
    
    if (ffCount < 3) {
        Debug.warning("[NEXTION] Casovna omejitev string dogodka");
        return false;
    }
    
    Serial.print("[NEXTION] String: '");
    Serial.print(data);
    Serial.println("'");
    
    return true;
}

/**
 * @brief Izvede funkcijo readNumericEventData.
 * 
@param value Vhodni parameter funkcije readNumericEventData.
 * 
@return Rezultat izvajanja funkcije readNumericEventData.
 */
bool NextionDisplay::readNumericEventData(int32_t& value) {
    // Format: 0x71 [4 bytes little-endian] 0xFF 0xFF 0xFF
    if (serial->available() < 8) {
        return false;
    }
    
    uint8_t buffer[8];
    if (serial->readBytes(buffer, 8) != 8) {
        return false;
    }
    
    // Validacija
    if (buffer[0] != 0x71 || buffer[5] != 0xFF || buffer[6] != 0xFF || buffer[7] != 0xFF) {
        Debug.warning("[NEXTION] Neveljaven numeric dogodek");
        return false;
    }
    
    // Little-endian 32-bit number
    value = buffer[1] | (buffer[2] << 8) | (buffer[3] << 16) | (buffer[4] << 24);
    
    Serial.print("[NEXTION] Numeric: ");
    Serial.println(value);
    
    return true;
}

/**
 * @brief Izvede funkcijo setText.
 * 
@param obj Vhodni parameter funkcije setText.
 * 
@param text Vhodni parameter funkcije setText.
 */
void NextionDisplay::setText(const char* obj, const char* text) {
    if (!canSendPageData()) {
        return;
    }
#if PRINT_DEBUG_NEX
    Serial.print("[NX_text->] ");
    Serial.print(obj);
    Serial.print(".txt=\"");
    Serial.print(text);
    Serial.println("\"");
#endif
    serial->print(obj);
    serial->print(".txt=\"");
    serial->print(text);
    serial->print("\"");
    endCommand();
}

/**
 * @brief Izvede funkcijo setNumber.
 * 
@param obj Vhodni parameter funkcije setNumber.
 * 
@param value Vhodni parameter funkcije setNumber.
 */
void NextionDisplay::setNumber(const char* obj, int32_t value) {
    if (!canSendPageData()) {
        return;
    }
#if PRINT_DEBUG_NEX
    Serial.print("[NX_number->] ");
    Serial.print(obj);
    Serial.print(".val=");
    Serial.println(value);
#endif
    serial->print(obj);
    serial->print(".val=");
    serial->print(value);
    endCommand();
}

/**
 * @brief Izvede funkcijo setProgress.
 * 
@param obj Vhodni parameter funkcije setProgress.
 * 
@param value Vhodni parameter funkcije setProgress.
 */
void NextionDisplay::setProgress(const char* obj, int32_t value) {
    if (!canSendPageData()) {
        return;
    }
    // Progress bar - vrednost 0-100
#if PRINT_DEBUG_NEX
    Serial.print("[NX_progress->] ");
    Serial.print(obj);
    Serial.print(".val=");
    Serial.println(value);
#endif
    serial->print(obj);
    serial->print(".val=");
    serial->print(value);
    endCommand();
}

/**
 * @brief Izvede funkcijo showPage.
 * 
@param pageId Vhodni parameter funkcije showPage.
 */
void NextionDisplay::showPage(uint8_t pageId) {
    if (!displayReady) {
        return;  // Ignoriraj ukaze dokler display ni pripravljen
    }
    if (pageChangePending) {
        requestedPage = pageId;
        return;
    }
    pageChangePending = true;
    requestedPage = pageId;
    sendPageRequest(pageId);
}

/**
 * @brief Izvede funkcijo sendPageRequest.
 * 
@param pageId Vhodni parameter funkcije sendPageRequest.
 */
void NextionDisplay::sendPageRequest(uint8_t pageId) {
    inFlightPage = pageId;
    pageRequestTime = millis();
    pageTimeoutReported = false;
#if PRINT_DEBUG_NEX
    Serial.print("[NX_page->] ");
    Serial.print("page ");
    Serial.println(pageId);
#endif
    serial->print("page ");
    serial->print(pageId);
    endCommand();
}

/**
 * @brief Izvede funkcijo sendRawCommand.
 * 
@param cmd Vhodni parameter funkcije sendRawCommand.
 */
void NextionDisplay::sendRawCommand(const char* cmd) {
    // Pošlje custom ukaz (za atribute kot vvs0, ipd.)
    sendCommand(cmd);
}

/**
 * @brief Izvede funkcijo setGlobalVariable.
 * 
@param varName Vhodni parameter funkcije setGlobalVariable.
 * 
@param value Vhodni parameter funkcije setGlobalVariable.
 */
void NextionDisplay::setGlobalVariable(const char* varName, int32_t value) {
    // Nastavi globalno spremenljivko (Variable v Nextion HMI)
    if (!canSendPageData()) {
        return;  // Ignoriraj ukaze dokler display ni pripravljen
    }
#if PRINT_DEBUG_NEX
    Serial.print("[NX_global->] ");
    Serial.print(varName);
    Serial.print(".val=");
    Serial.println(value);
#endif
    serial->print(varName);
    serial->print(".val=");
    serial->print(value);
    endCommand();
}

/**
 * @brief Izvede funkcijo getGlobalVariable.
 * 
@param varName Vhodni parameter funkcije getGlobalVariable.
 * 
@return Rezultat izvajanja funkcije getGlobalVariable.
 */
int32_t NextionDisplay::getGlobalVariable(const char* varName) {
    if (!canSendPageData()) {
        Debug.warning("[NEXTION] Branje spremenljivke ni mogoce med menjavo strani");
        return -1;
    }
    // Preberi globalno spremenljivko
    serial->print("get ");
    serial->print(varName);
    serial->print(".val");
    endCommand();
    
    // Počakaj na odgovor (4 byte number return)
    delay(50);
    if (serial->available() >= 8) {
        if (serial->read() == 0x71) {  // Numeric return header
            uint32_t value = 0;
            value = serial->read();
            value |= serial->read() << 8;
            value |= serial->read() << 16;
            value |= serial->read() << 24;
            
            // Preberi končna 3x 0xFF
            serial->read();
            serial->read();
            serial->read();
            
            return (int32_t)value;
        }
    }
    return -1;  // Error
}

/**
 * @brief Izvede funkcijo enableManualButtons.
 * 
@param enable Vhodni parameter funkcije enableManualButtons.
 */
void NextionDisplay::enableManualButtons(bool enable) {
    // Omogoči/onemogoči vse ročne gumbe
    setButtonState("bBrus", enable);
    setButtonState("bPnev", enable);
    setButtonState("bGor", enable);
    setButtonState("bDol", enable);
}

// ===== POŠILJANJE PODATKOV =====

/**
 * @brief Izvede funkcijo setMode.
 * 
@param mode Vhodni parameter funkcije setMode.
 */
void NextionDisplay::setMode(const char* mode) {
    // OPOMBA: tMode objekt ne obstaja več na nobeni strani
    // Mode se spreminja samo z stikalom S1, ki sproži preklop strani:
    //   - MODE_OFF -> page1 (pgModeOFF)
    //   - MODE_MANUAL -> page2 (pgModeMAN)  
    //   - MODE_AUTO -> page3 (pgModeAUTO)
    // Ta funkcija je ohranjena za backward compatibility, vendar ne dela ničesar
    
    lastMode = String(mode);  // Posodobi samo buffer
}

/**
 * @brief Izvede funkcijo setCycles.
 * 
@param current Vhodni parameter funkcije setCycles.
 * 
@param target Vhodni parameter funkcije setCycles.
 */
void NextionDisplay::setCycles(uint8_t current, uint8_t target) {
    if (current != lastCompletedCycles || target != lastCycles) {
        char buffer[16];
        
        if (target == 99) {  // Continuous mode
            sprintf(buffer, "%d/0", current);
        } else {
            sprintf(buffer, "%d/%d", current, target);
        }
        
        // Pošlji setText samo če smo na page3 (pgModeAUTO), kjer je polje "tCikli"
        if (currentPage == 3) {
            setText("tCikli", buffer);
        }
        
        lastCompletedCycles = current;
        lastCycles = target;
    }
}

// FUNKCIJA ZAKOMENTIRANA - tAngle objekt ne obstaja več na nobeni strani
// Ta funkcija je povzročala 0x1A napake (Invalid variable/attribute)
/*
void NextionDisplay::setAngle(float angle) {
    if (abs(angle - lastAngle) > 0.1) {  // Posodobi samo če se spremeni za več kot 0.1°
        char buffer[16];
        sprintf(buffer, "%.1f°", angle);
        setText("tAngle", buffer);
        
        lastAngle = angle;
    }
}
*/

// ZAKOMENTIRANO - xAngleStart in xAngleStop se pošiljata pri preklopu na stran kjer obstajata
// Funkcija ni več potrebna, ker objekta ne obstajata na vseh straneh
/*
void NextionDisplay::setAngleRange(float angleStart, float angleStop) {
    if (abs(angleStart - lastAngleStart) > 0.1) {
        char buffer[16];
        sprintf(buffer, "%.1f\xB0", angleStart);  // \xB0 = ° znak
        setText("xAngleStart", buffer);
        lastAngleStart = angleStart;
        
        // Nastavi tudi globalno spremenljivko (int * 10)
        setGlobalVariable("vaAngleStart", (int32_t)(angleStart * 10));
    }
    
    if (abs(angleStop - lastAngleStop) > 0.1) {
        char buffer[16];
        sprintf(buffer, "%.1f\xB0", angleStop);  // \xB0 = ° znak
        setText("xAngleStop", buffer);
        lastAngleStop = angleStop;
        
        // Nastavi tudi globalno spremenljivko (int * 10)
        setGlobalVariable("vaAngleStop", (int32_t)(angleStop * 10));
    }
}
*/

void NextionDisplay::setStatus(const char* status) {
    if (!canSendPageData() || currentPage != 3) {
        return;
    }
    if (String(status) != lastStatus) {
        setText("tStatus_pg3", status);
        lastStatus = String(status);
        
        // Spremeni barvo ozadja glede na stanje
        // if (strcmp(status, "Stop") == 0) {
        //     sendCommand("tStatus_pg3.bco=63488");  // Rdeča
        // } else if (strcmp(status, "Pripravljen") == 0) {
        //     sendCommand("tStatus_pg3.bco=1024");   // Modra
        // } else if (strcmp(status, "Run") == 0) {
        //     sendCommand("tStatus_pg3.bco=2016");   // Zelena
        // } else {
        //     // Vse ostalo (vključno z alarm sporočili) = rdeča
        //     sendCommand("tStatus_pg3.bco=63488");  // Rdeča
        // }
    }
}

/**
 * @brief Izvede funkcijo setStatusError.
 * 
@param error Vhodni parameter funkcije setStatusError.
 */
void NextionDisplay::setStatusError(bool error) {
    if (!canSendPageData() || currentPage != 3) {
        return;
    }
    sendCommand(error ? "tStatus_pg3.pco=63488" : "tStatus_pg3.pco=0");
}

/**
 * @brief Izvede funkcijo setButtonState.
 * 
@param button Vhodni parameter funkcije setButtonState.
 * 
@param enabled Vhodni parameter funkcije setButtonState.
 */
void NextionDisplay::setButtonState(const char* button, bool enabled) {
    if (!canSendPageData()) {
        return;
    }
    // Spremeni barvo texta buttona (aktiven/neaktiven)
    serial->print(button);
    serial->print(".pco=");
    serial->print(enabled ? "0" : "54970");  // 0=črna(aktiven), 54970=siva(neaktiven)
    endCommand();
    
    // Omogoči/onemogoči button (touch)
    serial->print("tsw ");
    serial->print(button);
    serial->print(",");
    serial->print(enabled ? "1" : "0");
    endCommand();
}

/**
 * @brief Izvede funkcijo setBrusState.
 * 
@param active Vhodni parameter funkcije setBrusState.
 */
void NextionDisplay::setBrusState(bool active) {
    if (active != lastBrusState) {
        // Spremeni barvo buttona (pco = text color)
        if (active) {
            sendCommand("bBrus.bco=2016");  // Zelena ko je aktiven
        } else {
            sendCommand("bBrus.bco=50712"); // Siva ko ni aktiven
        }
        lastBrusState = active;
    }
}

/**
 * @brief Izvede funkcijo setPnevState.
 * 
@param active Vhodni parameter funkcije setPnevState.
 */
void NextionDisplay::setPnevState(bool active) {
    if (active != lastPnevState) {
        // Spremeni barvo buttona
        if (active) {
            sendCommand("bPnev.bco=2016");  // Zelena ko je aktiven
        } else {
            sendCommand("bPnev.bco=50712"); // Siva ko ni aktiven
        }
        lastPnevState = active;
    }
}

// ===== BRANJE DOGODKOV (deprecated - uporabi callback sistem) =====

/**
 * @brief Izvede funkcijo available.
 * 
@return Rezultat izvajanja funkcije available.
 */
bool NextionDisplay::available() {
    return serial->available() > 2;  // Minimalno 3 bajti za validen event
}

/**
 * @brief Izvede funkcijo readTouchEvent.
 * 
@return Rezultat izvajanja funkcije readTouchEvent.
 */
uint8_t NextionDisplay::readTouchEvent() {
    // DEPRECATED - uporabi callback sistem z onTouch()
    // Ohranjen za backward compatibility
    NextionTouchEvent event;
    if (readTouchEventData(event)) {
        return event.componentId;
    }
    return 0;
}

/**
 * @brief Izvede funkcijo readTouchReleaseEvent.
 * 
@return Rezultat izvajanja funkcije readTouchReleaseEvent.
 */
uint8_t NextionDisplay::readTouchReleaseEvent() {
    // DEPRECATED - uporabi callback sistem z onTouch()
    // Ohranjen za backward compatibility
    NextionTouchEvent event;
    if (readTouchEventData(event)) {
        return event.componentId;
    }
    return 0;
}

/**
 * @brief Izvede funkcijo readString.
 * 
@return Rezultat izvajanja funkcije readString.
 */
String NextionDisplay::readString() {
    // DEPRECATED - uporabi callback sistem z onString()
    // Ohranjen za backward compatibility
    String data;
    readStringEventData(data);
    return data;
}

/**
 * @brief Izvede funkcijo parseAngleSettings.
 * 
@param data Vhodni parameter funkcije parseAngleSettings.
 * 
@param startAngle Vhodni parameter funkcije parseAngleSettings.
 * 
@param endAngle Vhodni parameter funkcije parseAngleSettings.
 * 
@return Rezultat izvajanja funkcije parseAngleSettings.
 */
bool NextionDisplay::parseAngleSettings(String data, float &startAngle, float &endAngle) {
    // DEPRECATED - parsiranje se sedaj izvaja v callback funkciji
    // Ohranjen za backward compatibility
    // Parsira string formata "ID5:357;ID6:80"
    // ID5:357 = 35.7°, ID6:80 = 8.0°
    
    Serial.print("[NEXTION] Parsing angle string: ");
    Serial.println(data);
    
    int id5Pos = data.indexOf("ID5:");
    int id6Pos = data.indexOf("ID6:");
    
    if (id5Pos == -1 || id6Pos == -1) {
        Debug.warning("[NEXTION] Manjka ID5 ali ID6");
        return false;
    }
    
    // Najdi separatorje
    int semicolonPos = data.indexOf(";", id5Pos);
    
    if (semicolonPos == -1) {
        Debug.warning("[NEXTION] Manjka podpicje v podatkih o kotih");
        return false;
    }
    
    // Ekstrahiraj vrednosti
    String startStr = data.substring(id5Pos + 4, semicolonPos);  // "ID5:" = 4 znaki
    String endStr = data.substring(id6Pos + 4);  // "ID6:" = 4 znaki
    
    // Odstrani morebitne neželene znake na koncu
    endStr.trim();
    
    // Konvertiraj v float (vrednost je *10)
    int startVal = startStr.toInt();
    int endVal = endStr.toInt();
    
    startAngle = startVal / 10.0;
    endAngle = endVal / 10.0;
    
    Serial.print("[NEXTION] Parsed: Start=");
    Serial.print(startAngle);
    Serial.print("°, End=");
    Serial.print(endAngle);
    Serial.println("°");
    
    return true;
}

/**
 * @brief Izvede funkcijo update.
 * 
@param long Vhodni parameter funkcije update.
 */
void NextionDisplay::update(unsigned long) {
    if ((startupBytesMatched > 0 || rxBufferIndex > 0) &&
        static_cast<unsigned long>(millis() - lastRxTime) >= 1000) {
        Debug.warning("[NEXTION] Casovna omejitev nepopolnega dogodka");
        startupBytesMatched = 0;
        rxBufferIndex = 0;
        errorCount++;
    }

    // Procesiranje dogodkov
    const int MAX_EVENTS_PER_UPDATE = 10;
    int eventsThisUpdate = 0;
    
    while (!startupDetected && serial->available() && eventsThisUpdate < MAX_EVENTS_PER_UPDATE) {
        int availableBefore = serial->available();
        if (readEvent()) {
            eventsThisUpdate++;
        }
        if (startupDetected) {
            break;
        }
        if (serial->available() >= availableBefore) {
            break;
        }
        yield();
    }

    if (pageChangePending && !pageTimeoutReported &&
        static_cast<unsigned long>(millis() - pageRequestTime) >= 3000) {
        Debug.warning("[NEXTION] Ni potrditve PAGE za stran %u", static_cast<unsigned>(inFlightPage));
        pageTimeoutReported = true;
        errorCount++;
    }
    
    // Preveri health status
    if (!isHealthy() && !healthWarningReported) {
        Debug.warning("[NEXTION] Povecano stevilo napak: %u", static_cast<unsigned>(errorCount));
        healthWarningReported = true;
    } else if (isHealthy()) {
        healthWarningReported = false;
    }
}

// ===== STATUS IN STATISTIKA =====

/**
 * @brief Izvede funkcijo resetStatistics.
 */
void NextionDisplay::resetStatistics() {
    errorCount = 0;
    eventsProcessed = 0;
    healthWarningReported = false;
    Serial.println("[NEXTION] Statistics reset");
}

/**
 * @brief Izvede funkcijo isHealthy.
 * 
@return Rezultat izvajanja funkcije isHealthy.
 */
bool NextionDisplay::isHealthy() const {
    // Komunikacija je zdrava če:
    // - Ni preveč napak (max 10% od vseh dogodkov)
    // - Ali manj kot 100 napak absolut no
    if (eventsProcessed == 0) {
        return errorCount < 10;
    }
    
    float errorRate = (float)errorCount / (float)(eventsProcessed + errorCount);
    return errorRate < 0.1 && errorCount < 100;
}

/**
 * @brief Izvede funkcijo printDebugInfo.
 */
void NextionDisplay::printDebugInfo() {
    Serial.println("===== NEXTION DEBUG INFO =====");
    Serial.print("Events processed: ");
    Serial.println(eventsProcessed);
    Serial.print("Errors: ");
    Serial.println(errorCount);
    Serial.print("Error rate: ");
    if (eventsProcessed > 0) {
        float errorRate = (float)errorCount / (float)(eventsProcessed + errorCount) * 100.0;
        Serial.print(errorRate, 2);
        Serial.println("%");
    } else {
        Serial.println("N/A");
    }
    Serial.print("Health status: ");
    Serial.println(isHealthy() ? "OK" : "ERROR");
    Serial.print("RX buffer available: ");
    Serial.println(serial->available());
    Serial.println("==============================");
}

// ===== DEBUG =====

/**
 * @brief Izvede funkcijo test.
 */
void NextionDisplay::test() {
    Serial.println("[NEXTION] Running test...");
    
    // setText("t0", "TEST OK");
    // delay(500);
    
    // setNumber("n0", 123);
    delay(500);
    
    Serial.println("[NEXTION] Test complete");
}
