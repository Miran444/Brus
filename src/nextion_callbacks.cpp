#include <Arduino.h>
#include <DebugSerial.h>
#include <Preferences.h>
#include "nextion_callbacks.h"
#include "reference_run.h"
#include "inputs.h"
#include "outputs.h"
#include "nextion.h"
#include "as5600.h"
#include "idle_display.h"
#include "config.h"

// ===== NEXTION CALLBACK FUNKCIJE =====
/**
 * @brief Izvede funkcijo onNextionTouch.
 * 
@param pageId Vhodni parameter funkcije onNextionTouch.
 * 
@param componentId Vhodni parameter funkcije onNextionTouch.
 * 
@param isPress Vhodni parameter funkcije onNextionTouch.
 */
void onNextionTouch(uint8_t pageId, uint8_t componentId, bool isPress) {
  if (currentPage == 1) {
    idleDisplayTimer.reset();
    display.setBacklightEnabled(true);
  }
  if (emergencyStopActive) return;
  if (isPress && display.isPageChangePending()) return;

  if (isPress) {
    handleTouchPress(componentId);
  } else {
    handleTouchRelease(componentId);
  }
}

/**
 * @brief Izvede funkcijo onNextionPageChange.
 * 
@param pageId Vhodni parameter funkcije onNextionPageChange.
 */
void onNextionPageChange(uint8_t pageId) {
  handlePageChange(pageId);
}

/**
 * @brief Izvede funkcijo onNextionString.
 * 
@param data Vhodni parameter funkcije onNextionString.
 */
void onNextionString(const String& data) {
  handleStringData(data);
}

/**
 * @brief Izvede funkcijo onNextionNumeric.
 * 
@param value Vhodni parameter funkcije onNextionNumeric.
 */
void onNextionNumeric(int32_t value) {
  Serial.print("[NEXTION] Numeric value: ");
  Serial.println(value);
}


// ===== OBDELAVA NEXTION STRING EVENTS =====
/**
 * @brief Izvede funkcijo handleStringData.
 * 
@param data Vhodni parameter funkcije handleStringData.
 */
void handleStringData(const String& data) {
  if (data.length() == 0) return;
  
  // Preveri če je PAGE: event
  if (data.startsWith("PAGE:")) {
    // Format: "PAGE:X" kjer je X hex številka strani (0-7)
    String pageHex = data.substring(5);
    uint8_t newPage = (uint8_t)strtol(pageHex.c_str(), NULL, 16);
    if (emergencyStopActive) {
      s1PageChangePending = false;
      if (emergencyStopPageFallback && newPage == 1) {
        currentPage = newPage;
        display.setCurrentPage(newPage);
        showEmergencyStopStatus();
      } else if (newPage != currentPage) {
        display.showPage(currentPage);
      } else {
        showEmergencyStopStatus();
      }
      return;
    }

    Serial.print("[PAGE] Event: ");
    Serial.println(newPage);
    handlePageChange(newPage);
    return;
  }

  if (emergencyStopActive) return;
  
  // DIR checkbox event (page8 - pgMagCal)
  if (data.startsWith("DIR:")) {
    int dirValue = data.substring(4).toInt();
    as5600DirCW = (dirValue == 0);  // 0=CW, 1=CCW
    
    // Posodobi DIR pin
    digitalWrite(AS5600_DIR, as5600DirCW ? LOW : HIGH);
    
    // POMEMBNO: Počakaj da se AS5600 odzove na DIR spremembo
    delay(20);
    
    // Shrani v Preferences
    preferences.begin("brus", false);
    preferences.putBool("as5600DirCW", as5600DirCW);
    preferences.end();
    
    Serial.print("[DIR] AS5600 smer nastavljena na: ");
    Serial.println(as5600DirCW ? "CW (clockwise)" : "CCW (counterclockwise)");
    
    // Posodobi prikaz (po delay-u ko je AS5600 že odzval)
    updateMagnetCalibrationDisplay(false);
    return;
  }
  
  // Preveri če je ID14: event (hRocno slider na page2)
  if (data.startsWith("ID14:")) {
    String valueStr = data.substring(5);
    uint8_t value = valueStr.toInt();
    if (value < 50) value = 50;
    if (value > 100) value = 100;
    speedRocno = value;
    Serial.print("[hRocno] Hitrost ročno: ");
    Serial.print(speedRocno);
    Serial.println("%");
    
    // Posodobi text polje t1 (id=15) na strani 2
    char buffer[8];
    sprintf(buffer, "%d", speedRocno);
    display.setText("t1", buffer);
    
    saveSpeedsToPreferences();
    return;
  }
  
  // Preveri če je ID2: event (hZacetni slider na page6)
  if (data.startsWith("ID2:")) {
    String valueStr = data.substring(4);
    uint8_t value = valueStr.toInt();
    if (value < 50) value = 50;
    if (value > 100) value = 100;
    speedZacetni = value;
    Serial.print("[hZacetni] Hitrost začetni: ");
    Serial.print(speedZacetni);
    Serial.println("%");
    saveSpeedsToPreferences();
    return;
  }
  
  // Preveri če je ID6: event - lahko je hSredina (page6) ALI xStartAngle (page7)
  if (data.startsWith("ID6:")) {
    String valueStr = data.substring(4);
    
    // page6 (pgSpeed): ID6 = hSredina slider (hitrost 50-100%)
    if (currentPage == 6) {
      uint8_t value = valueStr.toInt();
      if (value < 50) value = 50;
      if (value > 100) value = 100;
      speedSredina = value;
      Serial.print("[hSredina] Hitrost sredina: ");
      Serial.print(speedSredina);
      Serial.println("%");
      saveSpeedsToPreferences();
      return;
    }
    
    // page7 (pgAngle): ID6 = xStartAngle (začetni kot × 10)
    if (currentPage == 7) {
      receivedID6 = valueStr.toInt();
      Serial.print("[ID6] xStartAngle prejeto: ");
      Serial.print(receivedID6);
      Serial.print(" (");
      Serial.print(receivedID6 / 10.0, 1);
      Serial.println("°)");
      
      // Če imamo obe vrednosti, obdelaj in shrani
      if (receivedID5 >= 0) {
        processSavedAngles();
      }
      return;
    }
    
    // Če nismo na page6 ali page7, ignoriraj
    Serial.print("[ID6] Neznan kontekst - currentPage: ");
    Serial.println(currentPage);
    return;
  }
  
  // Preveri če je ID8: event (hKoncni slider na page6)
  if (data.startsWith("ID8:")) {
    String valueStr = data.substring(4);
    uint8_t value = valueStr.toInt();
    if (value < 50) value = 50;
    if (value > 100) value = 100;
    speedKoncni = value;
    Serial.print("[hKoncni] Hitrost končni: ");
    Serial.print(speedKoncni);
    Serial.println("%");
    saveSpeedsToPreferences();
    return;
  }
  
  // Parsing kotov iz page7 (pgAngle) - bSave gumb pošlje dva ločena eventa:
  // 1. "#ID5:" + 2 bajta (xStopAngle.val) - končni kot × 10
  // 2. "#ID6:" + 2 bajta (xStartAngle.val) - začetni kot × 10
  
  // Preveri če je ID5: event (xStopAngle na page7)
  if (data.startsWith("ID5:") && currentPage == 7) {
    String valueStr = data.substring(4);
    receivedID5 = valueStr.toInt();
    Serial.print("[ID5] xStopAngle prejeto: ");
    Serial.print(receivedID5);
    Serial.print(" (");
    Serial.print(receivedID5 / 10.0, 1);
    Serial.println("°)");
    
    // Če imamo obe vrednosti, obdelaj in shrani
    if (receivedID6 >= 0) {
      processSavedAngles();
    }
    return;
  }
}


/**
 * @brief Izvede funkcijo handleTouchPress.
 * 
@param componentId Vhodni parameter funkcije handleTouchPress.
 */
void handleTouchPress(uint8_t componentId) {
  Serial.print("Touch Press: ");
  Serial.println(componentId);
  
  // ===== PAGE 2 - pgModeMAN (ROČNI NAČIN) =====
  if (currentPage == 2) {
    switch(componentId) {
      case 4: { // bGor - začni premik gor
        bGorPressed = true;
        uint8_t pwmSpeed = speedToPWM(speedRocno);
        outputs.moveSpindleUp(pwmSpeed);
        break;
      }
        
      case 5: { // bDol - začni premik dol
        bDolPressed = true;
        uint8_t pwmSpeed = speedToPWM(speedRocno);
        outputs.moveSpindleDown(pwmSpeed);
        break;
      }
        
      case 6:  // bBrus - toggle motor kamna
        brusActive = !brusActive;
        outputs.setGrindingMotor(brusActive);
        display.setBrusState(brusActive);

        break;
        
      case 7: { // bPnev - toggle ventil noža (samo če je kot v mejah)
        // Preveri ali je kot v mejah (samo če je kalibracija izvedena)
        if (anglesCalibrated) {
          float currentAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
          if (currentAngle >= calibratedMinAngle && currentAngle <= calibratedMaxAngle) {
            pnevActive = !pnevActive;
            outputs.setKnifePusher(pnevActive);
            display.setPnevState(pnevActive);
#if PRINT_DEBUG_BPNEV
            Serial.print("[bPnev] Ventil noža: ");
            Serial.println(pnevActive ? "ON" : "OFF");
#endif
          } else {
            Debug.warning("[bPnev] Kot %.1f izven mej %.1f-%.1f",
                          currentAngle, calibratedMinAngle, calibratedMaxAngle);
            display.setText("tStatus_pg2", "NAPAKA: Kot izven mej!");
          }
        } else {
          // Ni kalibracije - dovoli uporabo brez preverjanja
          pnevActive = !pnevActive;
          outputs.setKnifePusher(pnevActive);
          display.setPnevState(pnevActive);
#if PRINT_DEBUG_BPNEV
          Serial.print("[bPnev] Ventil noža: ");
          Serial.println(pnevActive ? "ON" : "OFF");
#endif
        }
        break;
      }
        
      default:
        Serial.print("Neznan gumb ID na page2: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 3 - pgModeAUTO =====
  else if (currentPage == 3) {
    switch(componentId) {
      case 9: { // bStart - začni/ustavi avtomatski cikel
        // Če je cikel v ERROR stanju, RESET
        if (autoCycle.hasError()) {
          Serial.println("========================================");
          Serial.println("[bStart] RESET PO NAPAKI");
          Serial.println("========================================");
          
          autoCycle.reset();
          autoModeActive = false;
          
          display.setText("bStart", "START");
          display.setText("tStatus_pg3", "Pripravljeno - pritisnite START");
          
          // Resetiraj cache
          lastBStartText = "START";
          lastStatusPg3 = "Pripravljeno - pritisnite START";
          
          // Ne kliči updateAutoModeReadiness() - vse je že nastavljeno
          break;
        }
        
        // Če je cikel že aktiven, ga ustavi
        if (autoCycle.isRunning()) {
          Serial.println("========================================");
          Serial.println("[bStart] STOP AVTOMATSKEGA CIKLA");
          Serial.println("========================================");
          
          autoCycle.stop(true);
          autoModeActive = false;
          
          display.setText("bStart", "START");
          display.setText("tStatus_pg3", "Ustavljanje cikla...");
          
          // Resetiraj cache da se omogočijo nadaljnja posodabljanja
          lastBStartText = "START";
          lastStatusPg3 = "Ustavljanje cikla...";
          
          // Posodobi bStart omogočenost
          updateAutoModeReadiness();
          break;
        }
        
        startAutoCycleFromRequest();
        break;
      }
        
      default:
        Serial.print("Neznan gumb ID na page3: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 4 - pgSettings (MENU) =====
  // Gumbi (bRef, bSpeed, bNastaviKote) že v GUI odpirajo strani,
  // zato Touch Press handler ni potreben
  
  // ===== PAGE 5 - pgRef (REFERENČNI HOD) =====
  else if (currentPage == 5) {
    switch(componentId) {
      case 3: { // bRefStart - začni/ustavi referenčni hod
        // Če je ref. hod že aktiven, ga ustavi
        if (refState != REF_IDLE) {
          // Serial.println("[bRefStart] STOP referenčnega hoda");
          Debug.info("[Ref] KONEC: ustavljeno z gumbom");
          // Ustavi motor
          outputs.slowStopSpindle();
          referenceStopPending = outputs.isSpindleSlowingToStop();
          refState = REF_IDLE;
          
          display.setText("bRefStart", "START");
          setReferenceStatus(referenceStopPending ? "Ustavljanje referencnega hoda..." :
                                                    "Referencni hod ustavljen");
          
          // Preveri kot za ponovno omogočitev gumba
          float currentAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
          bool angleInRange = (currentAngle >= 0.0 && currentAngle <= 30.0);
          display.setButtonState("bRefStart", angleInRange && !referenceStopPending);
          break;
        }
        
        if (outputs.isSpindleMoving()) {
          Debug.warning("[bRefStart] Pocakajte, da se vreteno ustavi");
          setReferenceStatus("Pocakajte, da se vreteno ustavi!");
          break;
        }
        // Sicer začni nov ref. hod - preveri kot
        float currentAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
        if (currentAngle < 0.0 || currentAngle > 30.0) {
          setReferenceStatus("NAPAKA: Pozicioniraj vreteno med 0-30°!");
          break;
        }
        
        // Vse OK - začni referenčni hod
        Serial.println("[bRefStart] Začetek referenčnega hoda");
        startReferenceRun();
        display.setText("bRefStart", "STOP");
        break;
      }
        
      default:
        Serial.print("Neznan gumb ID na page5: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 7 - pgAngle (NASTAVITEV KOTOV) =====
  else if (currentPage == 7) {
    switch(componentId) {
      case 7:  // bNastaviKote - začni/nadaljuj nastavitev
        if (angleSettingMode == ANGLE_IDLE) {
          // Začni nastavitev začetnega kota
          angleSettingMode = ANGLE_SET_START;
          tempAngleStart = angleSensor.getCalibratedAngle(as5600AngleOffset);
          Serial.println("[bNastaviKote] Nastavljanje ZAČETNEGA kota - uporabite tipke S42(Gor)/S41(Dol)");
          display.setText("bNastaviKote", "Zacetni");
          updatePage7AngleDisplay();
        }
        else if (angleSettingMode == ANGLE_SET_START) {
          // Shrani začetni kot in začni nastavitev končnega
          tempAngleStart = angleSensor.getCalibratedAngle(as5600AngleOffset);
          angleSettingMode = ANGLE_SET_STOP;
          anglesChanged = true;
          tempAngleStop = angleSensor.getCalibratedAngle(as5600AngleOffset);
          Serial.print("[bNastaviKote] Začetni kot nastavljen: ");
          Serial.print(tempAngleStart, 1);
          Serial.println("°");
          Serial.println("[bNastaviKote] Nastavljanje KONČNEGA kota - uporabite tipke S42(Gor)/S41(Dol)");
          display.setText("bNastaviKote", "Koncni");
          updatePage7AngleDisplay();
        }
        else if (angleSettingMode == ANGLE_SET_STOP) {
          // Shrani končni kot in preveri veljavnost
          tempAngleStop = angleSensor.getCalibratedAngle(as5600AngleOffset);
          
          // Validacija: Začetni kot mora biti večji od končnega
          if (tempAngleStart <= tempAngleStop) {
            Debug.warning("[bNastaviKote] Zacetni kot %.1f mora biti vecji od koncnega %.1f",
                          tempAngleStart, tempAngleStop);
            angleSettingMode = ANGLE_IDLE;
            display.setText("bNastaviKote", "Nastavi");
            display.setText("tStatus_pg7", "NAPAKA: Začetni > končni!");
            return;
          }
          
          // Preveri ali so koti znotraj kalibriranih limitov
          if (anglesCalibrated) {
            if (tempAngleStart > calibratedMaxAngle) {
              Debug.warning("[bNastaviKote] Zacetni kot %.1f presega max %.1f",
                            tempAngleStart, calibratedMaxAngle);
              angleSettingMode = ANGLE_IDLE;
              display.setText("bNastaviKote", "Nastavi");
              display.setText("tStatus_pg7", "NAPAKA: Presežen max limit!");
              return;
            }
            if (tempAngleStop < calibratedMinAngle) {
              Debug.warning("[bNastaviKote] Koncni kot %.1f presega min %.1f",
                            tempAngleStop, calibratedMinAngle);
              angleSettingMode = ANGLE_IDLE;
              display.setText("bNastaviKote", "Nastavi");
              display.setText("tStatus_pg7", "NAPAKA: Presežen min limit!");
              return;
            }
          } else {
            Debug.warning("[bNastaviKote] Koti niso preverjeni - kalibracija ni opravljena");
          }
          
          // Koti so veljavni - pripravi za shranjevanje
          angleSettingMode = ANGLE_READY_TO_SAVE;
          anglesChanged = true;
          Serial.print("[bNastaviKote] Končni kot nastavljen: ");
          Serial.print(tempAngleStop, 1);
          Serial.println("°");
          Serial.println("[bNastaviKote] Koti pripravljeni - pritisnite bSave za shranitev");
          display.setText("bNastaviKote", "Cancel");
          display.setText("tStatus_pg7", "Pritisnite gumb Save za shranitev ali Cancel za preklic!");
          display.setButtonState("bSave", true);
          updatePage7AngleDisplay();
        }
        else if (angleSettingMode == ANGLE_READY_TO_SAVE) {
          // Četrti pritisk - resetiraj način (če uporabnik še ni shranil)
          angleSettingMode = ANGLE_IDLE;
          display.setText("bNastaviKote", "Nastavi");
          display.setButtonState("bSave", false);
          display.setText("tStatus_pg7", "Nastavitev preklicana");
          Serial.println("[bNastaviKote] Nastavitev preklicana");
        }
        break;
        
      // bSave (id=8) ne pošilja press eventa - pošilja vrednosti kotov (#ID5:, #ID6:)
      // Obdelava je v handleStringData
      
      default:
        Serial.print("Neznan gumb ID na page7: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 8 - pgMagCal (KALIBRACIJA MAGNETA) =====
  else if (currentPage == 8) {
    switch(componentId) {
      case 12:  // bSetZero - nastavi trenutni kot kot referenco (0°)
        Serial.println("[bSetZero] Nastavljam trenutni kot kot referenco (0°)");
        
        // Shrani trenutni kot kot offset
        as5600AngleOffset = inputs.getAngleEncoder()->getAngle();
        
        // Shrani v Preferences
        preferences.begin("brus", false);
        preferences.putFloat("as5600Offset", as5600AngleOffset);
        preferences.end();
        
        Serial.print("[bSetZero] Offset nastavljen na: ");
        Serial.print(as5600AngleOffset, 1);
        Serial.println("°");
        
        // Posodobi prikaz - xAngle bo pokazal 0.0°
        updateMagnetCalibrationDisplay(false);
        break;
        
      default:
        Serial.print("Neznan gumb ID na page8: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 1 - pgModeOFF =====
  else if (currentPage == 1) {
    switch(componentId) {
      case 20:  // bSettings - preklopi na page4 (pgSettings)
        Serial.println("[bSettings] Preklop na Page 4 - Nastavitve");
        display.showPage(4);
        break;
        
      default:
        Serial.print("Neznan gumb ID na page1: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 3 - pgModeAUTO =====
  else if (currentPage == 3) {
    switch(componentId) {
      case 9: { // bStart - začni avtomatski cikel
        // bStart se obravnava ob pritisku, ne ponovno ob spustu.
        break;
      }
        
      default:
        Serial.print("Neznan gumb ID na page3: ");
        Serial.println(componentId);
        break;
    }
  }
  // ===== PAGE 4 - pgSettings =====
  // Navigacijski meni brez Touch Press handlerjev (GUI pošlje PAGE: event)
}


/**
 * @brief Izvede funkcijo handleTouchRelease.
 * 
@param componentId Vhodni parameter funkcije handleTouchRelease.
 */
void handleTouchRelease(uint8_t componentId) {
  Serial.print("Touch Release: ");
  Serial.println(componentId);
  
  // ===== PAGE 2 - pgModeMAN BUTTONS =====
  if (currentPage == 2) {
    switch(componentId) {
      case 4:  // bGor - ustavi premik
        bGorPressed = false;
        outputs.stopSpindle();
        break;
        
      case 5:  // bDol - ustavi premik
        bDolPressed = false;
        outputs.stopSpindle();
        break;
        
      case 14: { // hRocno - slider za hitrost (Touch Release pošlje "ID14:x")
        // To obdelamo v handleNextionEvents() ko pride "ID14:x"
        Serial.println("[hRocno] Touch Release - čakam na ID14:value");
        break;
      }
        
      // bBrus (6) in bPnev (7) sta toggle gumba - brez Release akcije
      
      default:
        break;
    }
  }
  // ===== PAGE 6 - SPEED SETTINGS =====
  // Sliderji (hZacetni, hSredina, hKoncni) pošljejo text "IDX:Y"
  // To je obdelano v handleNextionEvents()
}


// ===== PAGE CHANGE HANDLER =====
/**
 * @brief Izvede funkcijo handlePageChange.
 * 
@param newPage Vhodni parameter funkcije handlePageChange.
 */
void handlePageChange(uint8_t newPage) {
  Serial.print("[PAGE] Preklop na stran ");
  Serial.println(newPage);
  s1PageChangePending = false;

  if (newPage != currentPage) {
    idleDisplayTimer.reset();
    display.setBacklightEnabled(true);
  }

  if (emergencyStopActive) {
    showEmergencyStopStatus();
    return;
  }

  if (isReferenceRunActive()) {
    failReferenceReturn("NAPAKA: Stran se je spremenila med referenciranjem!");
    if (newPage == 5) return;
    refState = REF_IDLE;
  }
  
  // Resetiraj xFloat cache ob spremembi strani
  resetXFloatCache();
  
  // Resetiraj tudi cache za periodične update-e (da se ponovno pošljejo ukazi)
  lastStatusPg2Cache = "";
  lastStatusPg5Cache = "";
  lastPomikStatusCache = "";
  
  // Resetiraj page3 cache
  lastCikliText = "";
  lastKamenText = "";
  lastCilinderText = "";
  lastStatusPg3 = "";
  lastBStartText = "";
  lastBStartEnabled = true;
  
  currentPage = newPage;
  display.setCurrentPage(newPage);  // Posodobi tudi v NextionDisplay
  
  // Posebna logika za vsako stran
  switch(newPage) {
    case 0:  // pgIntro
      Serial.println("  -> pgIntro (startup)");
      // Pošlji podatke v globalne spremenljivke na pgModeOFF
      // Format: Xfloat × 10, Number pa direktno
      display.setNumber("pgModeOFF.gMinAngle", (int32_t)(calibratedMinAngle * 10));
      display.setNumber("pgModeOFF.gMaxAngle", (int32_t)(calibratedMaxAngle * 10));
      display.setNumber("pgModeOFF.gStartAngle", (int32_t)(savedAngleStart * 10));
      display.setNumber("pgModeOFF.gStopAngle", (int32_t)(savedAngleStop * 10));
      display.setNumber("pgModeOFF.gSpeed", (int32_t)(speedRocno));  // Number - brez *10
      
      Serial.println("  -> Podatki poslani v pgModeOFF globalne spremenljivke");
      // pgIntro se avtomatsko preklopi na pgModeOFF
      break;
      
    case 1: { // pgModeOFF
      Serial.println("  -> pgModeOFF (osnovna stran)");
      
      // Nastavi systemReady flag - sistem je pripravljen za S1 mode tracking
      if (!systemReady) {
        systemReady = true;
        Serial.println("  -> Sistem READY - S1 mode tracking omogočen");
      }
      
      // Najprej pošlji trenutni kot xAngle (ostala xFloat polja se naložijo iz globalnih spr.)
      float displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      setXFloatValue("xAngle", displayAngle);

      // Posodobi prikaz hitrosti na zaslonu
      setNumberWithLength("nSpeed", speedSredina);

      // Preveri pogoje in nastavi statusno sporočilo
      String statusMsg = "";
      
      if (!anglesCalibrated) {
        statusMsg = "Najprej v Nastavitvah izvedite referencni hod!";
      } else if (!anglesConfigured) {
        statusMsg = "Nastavite zacetni in koncni kot!";
      } else {
        statusMsg = "Preklopite stikalo na MAN ali AUTO!";
      }
      
      display.setText("tStatus_pg1", statusMsg.c_str());
      Serial.print("  -> Status: ");
      Serial.println(statusMsg);
      
      // Preveri S1 stikalo in preklopi če je potrebno
      S1Mode mode = inputs.getS1Mode();
      lastS1Mode = mode;
      
      if (mode == MODE_MANUAL) {
        Serial.println("  -> S1 = MANUAL, preklop na pgModeMAN");
        s1PageChangePending = true;
        display.showPage(2);
      } else if (mode == MODE_AUTO) {
        Serial.println("  -> S1 = AUTO, preklop na pgModeAUTO");
        s1PageChangePending = true;
        display.showPage(3);
      } else {
        Serial.println("  -> S1 = OFF, ostajamo na pgModeOFF");
      }
      break;
    }
      
    case 2: { // pgModeMAN
      Serial.println("  -> pgModeMAN (ročni način)");
      
      // Najprej pošlji trenutni kot xAngle (ostala xFloat polja se naložijo iz globalnih spr.)
      float displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      setXFloatValue("xAngle", displayAngle);
      
      // Naloži hitrost iz preferences
      display.setProgress("hRocno", speedRocno);
      
      // Prikaži vrednost sliderja v text polju t1
      char buffer[8];
      sprintf(buffer, "%d", speedRocno);
      display.setText("t1", buffer);
      
      // Preveri pogoje in nastavi statusno sporočilo
      if (!anglesCalibrated) {
        display.setText("tStatus_pg2", "OPOZORILO: Ni referencnega hoda!");
        Debug.warning("[MAN] Ni referencnega hoda");
      } else {
        display.setText("tStatus_pg2", "Rocni nacin - uporabite tipke ali gumbe");
      }
      break;
    }
      
    case 3: { // pgModeAUTO
      Serial.println("  -> pgModeAUTO (avtomatski način)");
      display.setStatusError(autoCycle.hasError());
      
      // Najprej pošlji trenutni kot xAngle
      float displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      setXFloatValue("xAngle", displayAngle);
      
      // Naloži hitrost - uporablja se speedSredina
      setNumberWithLength("nSpeed", (int32_t)(speedSredina));  // Number z avtomatskim lenth
      
      // Inicializiraj tCikli - format "izvedeni/nastavljeni"
      S2Cycles cycles = inputs.getS2Cycles();
      char cikliText[20];
      if (cycles == CYCLES_CONTINUOUS) {
        sprintf(cikliText, "%d/0", autoCycle.getCompletedCycles());
      } else {
        sprintf(cikliText, "%d/%d", autoCycle.getCompletedCycles(), (int)cycles);
      }
      display.setText("tCikli", cikliText);
      
      // Nastavi tekst gumba bStart glede na stanje cikla
      if (autoCycle.hasError()) {
        display.setText("bStart", "RESET");
        display.setStatus(autoCycle.getErrorMessage().c_str());
      } else if (autoCycle.isRunning()) {
        display.setText("bStart", "STOP");
      } else {
        display.setText("bStart", "START");
      }
      
      // Preveri pogoje in nastavi statusno sporočilo ter bStart omogočenost
      updateAutoModeReadiness();
      break;
    }
      
    case 4:  // pgSettings
      Serial.println("  -> pgSettings (menu nastavitev)");
      // Ob vrnitvi iz nastavitvenih strani (5-8) ustavi vse
      if (outputs.isSpindleMoving()) {
        Serial.println("[pgSettings] Vrnitev iz nastavitev - ustavljam vreteno");
        outputs.stopSpindle();
      }
      // Če je bil aktiven referenčni hod, ga prekini
      if (refState != REF_IDLE) {
        Serial.println("[pgSettings] Prekinitev referenčnega hoda");
        refState = REF_IDLE;
      }
      break;
      
    case 5: { // pgRef
      Serial.println("  -> pgRef (referenčni hod)");
      
      // Najprej pošlji trenutni kot xAngle
      float displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      setXFloatValue("xAngle", displayAngle);
      
      // Resetiraj stanje referenčnega hoda - nov začetek
      refState = REF_IDLE;
      referenceRunCompleted = false;
      
      // Naloži globalne spremenljivke iz pgModeOFF (xMinAngle, xMaxAngle)
      // Te se avtomatsko nalagajo iz globalnih spremenljivk v Nextion GUI
      setXFloatValue("xMinAngle", calibratedMinAngle);
      setXFloatValue("xMaxAngle", calibratedMaxAngle);
      
      setNumberWithLength("nSpeed", REFERENCE_SPEED_PERCENT);
      
      // Resetiraj prikaze (samo če ref. hod ni aktiven)
      if (refState == REF_IDLE) {
        setNumberWithLength("nObrati", 0);
        setNumberWithLength("nCicleTime", 0);
        setXFloatValue("xRevPerAngle", revPerAngle);  // Prikaži trenutno vrednost
      }
      
      // Preveri ali je kot v mejah (0-30°) za omogočitev bRefStart
      // Ponovno preberi displayAngle (lahko se je spremenil)
      displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      bool angleInRange = (displayAngle >= 0.0 && displayAngle <= 30.0);
      Serial.print("  -> Trenutni kot: ");
      Serial.println(displayAngle, 1);
      Serial.print("  -> Kot v mejah 0-30°: ");
      Serial.println(angleInRange ? "DA" : "NE");
      // Pošljemo tudi stanje ferState na Serial monitor za debug
      Serial.print("  -> Stanje referenčnega hoda: ");
      Serial.println(refState == REF_IDLE ? "IDLE" : "ACTIVE");
      display.setButtonState("bRefStart", angleInRange && refState == REF_IDLE);
      
      // Nastavi tekst gumba bRefStart glede na stanje
      if (refState == REF_IDLE) {
        display.setText("bRefStart", "START");
        // Statusno sporočilo
        if (!angleInRange) {
          setReferenceStatus("NAPAKA: Pozicioniraj vreteno med 0-30°!");
        } else if (!anglesCalibrated) {
          setReferenceStatus("Pritisnite START za referenčni hod");
        } else {
          setReferenceStatus("OPOZORILO: Referenčni hod bo prepisal obstoječe!");
        }
      } else {
        display.setText("bRefStart", "STOP");
      }
      break;
    }
      
    case 6:  // pgSpeed
      Serial.println("  -> pgSpeed (hitrosti)");
      // Posodobi prikaz hitrosti
      display.setProgress("hZacetni", speedZacetni);
      display.setProgress("hSredina", speedSredina);
      display.setProgress("hKoncni", speedKoncni);
      //display.setProgress("hRocno", speedRocno);

      // Pošljemo tudi hitrosti v txt obliki v text boxe t5, t6, t7 (speedZacetni, speedSredina, speedKoncni)
      display.setText("t5", String(speedZacetni).c_str());
      display.setText("t6", String(speedSredina).c_str());
      display.setText("t7", String(speedKoncni).c_str());
      break;
      
    case 7: { // pgAngle
      Serial.println("  -> pgAngle (nastavitev kotov)");
      
      // Najprej pošlji trenutni kot xAngle
      float displayAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
      setXFloatValue("xAngle", displayAngle);
      
      // xMinAngle, xMaxAngle, xStartAngle, xStopAngle se naložijo avtomatsko iz globalnih spr.
      
      // Inicializiraj začasne kote
      tempAngleStart = savedAngleStart;
      tempAngleStop = savedAngleStop;
      anglesChanged = false;
      angleSettingMode = ANGLE_IDLE;
      updatePage7AngleDisplay();
      display.setButtonState("bSave", false);
      
      // Status
      display.setText("tStatus_pg7", "Uporabite gumb [Nastavi] za nastavitev kotov");
      break;
    }
    
    case 8: { // pgMagCal (kalibracija magneta)
      Serial.println("  -> pgMagCal (kalibracija magneta AS5600)");
      
      // Začetno stanje - preverjanje
      display.setText("tStatus_pg8", "Razdalja magneta: PREVERJANJE...");
      
      // POMEMBNO: Ponovno nastavi DIR pin iz spremenljivke (za primer da se je sistem resetiral)
      digitalWrite(AS5600_DIR, as5600DirCW ? LOW : HIGH);
      delay(20);  // Počakaj da se AS5600 odzove
      
      // Posodobi DIR checkbox stanje
      display.setNumber("cDir", as5600DirCW ? 0 : 1);  // 0=CW, 1=CCW
      
      // Posodobi prikaz (po delay-u ko je DIR že nastavljen)
      updateMagnetCalibrationDisplay(true);
      
      // Izpiši status senzorja (enkrat ob preklopu)
      angleSensor.printStatus();
      
      // Resetiraj časovnik za avtomatsko osvežitev
      lastMagnetCalUpdate = millis();
      
      Serial.println("  -> Stran aktivna: AGC vrednost se osveža vsakih 3s");
      Serial.println("  -> Optimalno območje: AGC 48-80 (64 ± 16)");
      Serial.print("  -> AS5600 DIR: ");
      Serial.println(as5600DirCW ? "CW (clockwise)" : "CCW (counterclockwise)");
      break;
    }
  }
}

