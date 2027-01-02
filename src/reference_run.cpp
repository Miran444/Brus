#include <Arduino.h>
#include <DebugSerial.h>
#include <Preferences.h>
#include "reference_run.h"
#include "inputs.h"
#include "outputs.h"
#include "nextion.h"
#include "as5600.h"

/**
 * @brief Izvede funkcijo setReferenceStatus.
 * 
@param status Vhodni parameter funkcije setReferenceStatus.
 */
void setReferenceStatus(const char* status) {
  extern String lastStatusPg5Cache;
  if (lastStatusPg5Cache != status) {
    if (strcmp(status, "NAPAKA: Pozicioniraj vreteno med 0-30°!") == 0) {
      Debug.warning("[Ref] Kot %.1f izven mej 0-30",
                    angleSensor.getCalibratedAngle(as5600AngleOffset));
    } else if (strcmp(status, "OPOZORILO: Referenčni hod bo prepisal obstoječe!") == 0) {
      Debug.warning("[Ref] Referencni hod bo prepisal obstojece podatke");
    }
    display.setText("tStatus_pg5", status);
    lastStatusPg5Cache = status;
  }
}

/**
 * @brief Izvede funkcijo startReferenceRun.
 */
void startReferenceRun() {

  Serial.println("========================================");
  Serial.println("REFERENCNI HOD - ZAGON");
  Serial.println("========================================");

  // Reset zaporedja
  referencePass = 1;

  elapsedTime50 = 0.0;
  elapsedTime100 = 0.0;

  elapsedTime_ref = 0.0;
  timesCalibrated = false;

  // Prvi hod pri 50 %
  startReferencePass(50);

  Debug.info("[Ref] START: 2 hoda (50 %% in 100 %%)");
}

/**
 * @brief Izvede funkcijo updateReferenceRun.
 */
void updateReferenceRun() {
  if ((refState == REF_FIND_MIN_DOWN || refState == REF_FIND_MIN_UP ||
       refState == REF_FIND_MAX) &&
/**
 * @brief Izvede funkcijo millis.
 * 
@param SPINDLE_MOVE_TIMEOUT Vhodni parameter funkcije millis.
 */
      millis() - refMotionStartTime >= SPINDLE_MOVE_TIMEOUT) {
    failReferenceReturn("NAPAKA: Cas referencnega pomika je potekel!");
    return;
  }

  float currentAngle = angleSensor.getCalibratedAngle(as5600AngleOffset);
  
  // Posodobi nObrati med izvajanjem
  setNumberWithLength("nObrati", (int32_t)refRevolutions);
  
  // === FAZA 1A: ISKANJE NAJNIŽJE TOČKE (DOL DO S43) ===
  if (refState == REF_FIND_MIN_DOWN) {
    // Preveri ali je S43 aktiven (najnižja točka)
    if (inputs.isSpindleAtBottom()) {
      // S43 je aktiven - dosežena najnižja točka!
      outputs.stopSpindle();
      delay(200);  // Kratka zakasnitev pred obratom smeri
      
      Serial.println("S43 aktiven - najnižja točka dosežena, obračam smer...");
      setReferenceStatus("S43 AKTIVEN - najnizja tocka!\rObracam smer motorja...\rFAZA 1B: Vreteno gre gor");
      Debug.info("[Ref] Faza 1B: S43 aktiven, vreteno gor do MIN kota");

      // Obrni smer - začni iti gor
      refState = REF_FIND_MIN_UP;
      Serial.println("Faza 1B: Vreteno gre gor - čakam S43 neaktiven + 0.5°...");
      uint8_t pwmSpeed = speedToPWM(REFERENCE_SPEED_PERCENT);
      refMotionStartTime = millis();
      outputs.moveSpindleUp(pwmSpeed);
    }
  }
  
  // === FAZA 1B: ISKANJE MIN KOTA (GOR OD S43 + 0.5°) ===
  else if (refState == REF_FIND_MIN_UP) {
    // Čakamo da S43 postane neaktiven
    if (!inputs.isSpindleAtBottom() && startMeasurementAngle == 0.0) {
      // S43 se je preklopil na "0" - začnemo merjenje!
      startMeasurementAngle = currentAngle;
      
      Serial.print("S43 preklop na 0 - začetek merjenja pri ");
      Serial.print(startMeasurementAngle, 1);
      Serial.println("°");
      
      Debug.process("[Ref] S43 neaktiven, zacetek merjenja pri %.1f", startMeasurementAngle);

      char statusMsg[200];
      sprintf(statusMsg, "S43 NEAKTIVEN - zacetek merjenja!\rKot: %.1f deg\rCakam +0.5 deg za minAngle...", startMeasurementAngle);
      setReferenceStatus(statusMsg);
    }
    
    // Če smo začeli merjenje, preveri ali smo prešli 0.5° od začetnega kota
    if (startMeasurementAngle > 0.0) {
      float deltaNadjenih = currentAngle - startMeasurementAngle;
      
      if (deltaNadjenih >= ANGLE_TOLERANCE) {
        // Prešli smo 0.5° - to je minAngle!
        measuredMinAngle = currentAngle;

        // Resetiraj števec obratov - začnemo šteti od tu naprej
        inputs.resetRevolutions();
        lastRevCount = 0;
        refRevolutions = 0;
        refStartTime = millis();  // Začni merjenje časa        
        
        Serial.print("MIN kot dosežen: ");
        Serial.print(measuredMinAngle, 1);
        Serial.println("° (0.5° nad S43 preklopom)");
        
        // Posodobi display - xMinAngle je Xfloat format (*10)
        display.setNumber("xMinAngle", (int32_t)(measuredMinAngle * 10));
        
        char statusMsg[200];
        sprintf(statusMsg, "MIN KOT DOLOCEN: %.1f deg\r(0.5 deg nad S43 preklopom)\rFAZA 2: Iskanje MAX kota...\rVreteno gre navzgor do S46", measuredMinAngle);
        setReferenceStatus(statusMsg);
        Debug.info("[Ref] Faza 2: MIN kot=%.1f, iskanje MAX kota (S46)", measuredMinAngle);
        
        // Preklopi na fazo 2
        refState = REF_FIND_MAX;
        Serial.println("Faza 2: Iskanje MAX kota - vreteno gre navzgor do S46...");
        // Motor že teče gor, samo nadaljujemo
      }
    }
  }
  
  // === FAZA 2: ISKANJE MAX KOTA ===
  else if (refState == REF_FIND_MAX) {
    // Štej obrate
    uint32_t currentRevCount = inputs.getRevolutions();
    if (currentRevCount > lastRevCount) {
      refRevolutions += (currentRevCount - lastRevCount);
      lastRevCount = currentRevCount;
      
      // Posodobi display števila obratov (nObrati je Number format)
      setNumberWithLength("nObrati", (int32_t)refRevolutions);
    }
    
    // Preveri ali je doseženo končno stikalo S46
    if (inputs.isSpindleAtTop()) {
      // S46 je aktiven - dosežen MAX kot!
      outputs.stopSpindle();

      if (!angleSensor.readCalibratedAngle(as5600AngleOffset, refAngleAtS46)) {
        failReferenceReturn("NAPAKA: Odčitek senzorja kota ni veljaven!");
        return;
      }

      // Max kot je 0.5° manj od trenutnega
      measuredMaxAngle = refAngleAtS46 - ANGLE_TOLERANCE;
      if (measuredMaxAngle <= measuredMinAngle) {
        failReferenceReturn("NAPAKA: Neveljaven MAX kot!");
        return;
      }
      refEndTime = millis();
      
      Debug.process("[Ref] Kot pri S46=%.1f, impulzi=%lu, cas=%lu ms", refAngleAtS46,
              static_cast<unsigned long>(refRevolutions),
              static_cast<unsigned long>(refEndTime - refStartTime));

      Serial.print("S46 aktiven - MAX kot dosežen: ");
      Serial.print(measuredMaxAngle, 1);
      Serial.println("° (-0.5° toleranca)");
      
      // Posodobi display - xMaxAngle je Xfloat format (*10)
      display.setNumber("xMaxAngle", (int32_t)(measuredMaxAngle * 10));

      refReturnStartTime = millis();
      refState = REF_RETURN_WAIT;
      setReferenceStatus("S46 AKTIVEN!\rPovratni pomik do MAX kota...");
      Debug.info("[Ref] Faza 3: S46 aktiven, povratek na MAX kot=%.1f", measuredMaxAngle);

    }
  }
  else if (refState == REF_RETURN_WAIT || refState == REF_RETURN_MAX) {
    float returnAngle;
    if (inputs.isTempAlarm()) {
      failReferenceReturn("NAPAKA: Temperaturni alarm med povratkom!");
    } else if (inputs.isSpindleAtBottom()) {
      failReferenceReturn("NAPAKA: S43 aktiven med povratkom!");
    } else if (millis() - refReturnStartTime >= SPINDLE_MOVE_TIMEOUT) {
      failReferenceReturn("NAPAKA: Cas povratnega pomika je potekel!");
    } else if (!angleSensor.readCalibratedAngle(as5600AngleOffset, returnAngle)) {
      failReferenceReturn("NAPAKA: Odcitek senzorja kota ni veljaven!");
    } else if (returnAngle > refAngleAtS46 + 1.0) {
      failReferenceReturn("NAPAKA: Kot se med povratkom povečuje!");
    } else if (returnAngle <= measuredMaxAngle) {
      outputs.stopSpindle();
      finishReferenceRun();
/**
 * @brief Izvede funkcijo millis.
 * 
@return Rezultat izvajanja funkcije millis.
 */
    } else if (refState == REF_RETURN_WAIT && millis() - refReturnStartTime >= 200) {
      refState = REF_RETURN_MAX;

      Debug.process("[Ref] Povratni pomik dol od kota %.1f", returnAngle);

      outputs.moveSpindleDown(speedToPWM(REFERENCE_SPEED_PERCENT));
    } else if (refState == REF_RETURN_MAX &&
               (!outputs.isSpindleMoving() || outputs.getSpindleDirection() != SPINDLE_DOWN)) {
      failReferenceReturn("NAPAKA: Povratni pomik je bil prekinjen!");
    }
  }
}

/**
 * @brief Izvede funkcijo failReferenceReturn.
 * 
@param message Vhodni parameter funkcije failReferenceReturn.
 */
void failReferenceReturn(const char* message) {
  outputs.stopSpindle();
  refState = REF_ERROR;
  referenceRunCompleted = false;
  // Zaporedje je zaključeno
  referencePass = 0;
  Debug.error("%s", message);
  display.setText("bRefStart", "RESET");
  setReferenceStatus(message);
}

/**
 * @brief Izvede funkcijo calculateElapsedTimeRef.
 * 
@param speedPercent Vhodni parameter funkcije calculateElapsedTimeRef.
 */
void calculateElapsedTimeRef(uint8_t speedPercent) {

  // Preveri veljavnost meritev
  if (elapsedTime50 <= 0.0 || elapsedTime100 <= 0.0) {
    elapsedTime_ref = 0.0;
    return;
  }

  // Izračun linearne enačbe
  refTimeSlope = (elapsedTime100 - elapsedTime50) / 50.0;

  refTimeOffset = elapsedTime50 - (refTimeSlope * 50.0);

  // Omejitev hitrosti na območje 50–100 %
  if (speedPercent < 50)
    speedPercent = 50;

  if (speedPercent > 100)
    speedPercent = 100;

  // Izračun predvidenega časa
  elapsedTime_ref = refTimeOffset +
                    refTimeSlope * speedPercent;

  Serial.println("========================================");
  Serial.println("IZRACUN CASOVNE KONSTANTE");
  Serial.print("Cas pri 50%: ");
  Serial.println(elapsedTime50, 2);

  Serial.print("Cas pri 100%: ");
  Serial.println(elapsedTime100, 2);

  Serial.print("Naklon: ");
  Serial.println(refTimeSlope, 4);

  Serial.print("Odmik: ");
  Serial.println(refTimeOffset, 4);

  Serial.print("Izracunan cas pri hitrosti: ");
  Serial.println(speedPercent);

  Serial.print("elapsedTime_ref: ");
  Serial.println(elapsedTime_ref, 2);
  Serial.println("========================================");

  Debug.process("[Ref] Casovna konstanta: t50=%.2f s, t100=%.2f s, naklon=%.4f, odmik=%.4f",
              elapsedTime50, elapsedTime100, refTimeSlope, refTimeOffset);
  Debug.process("[Ref] Izracunan cas pri %u %%: %.2f s",
              static_cast<unsigned>(speedPercent), elapsedTime_ref);

}

/**
 * @brief Izvede funkcijo startReferencePass.
 * 
@param speedPercent Vhodni parameter funkcije startReferencePass.
 */
void startReferencePass(uint8_t speedPercent) {

  REFERENCE_SPEED_PERCENT = speedPercent;

  // Reset spremenljivk posameznega hoda
  referenceRunCompleted = false;

  measuredMinAngle = 0.0;
  measuredMaxAngle = 0.0;
  startMeasurementAngle = 0.0;

  refRevolutions = 0;
  lastRevCount = inputs.getRevolutions();

  refStartTime = 0;
  refEndTime = 0;

  refAngleAtS46 = 0.0;

  // Začetek iskanja najnižje točke
  refState = REF_FIND_MIN_DOWN;

  Serial.println("========================================");
  Serial.print("REFERENCNI HOD - HITROST: ");
  Serial.print(speedPercent);
  Serial.println("%");
  Serial.println("Faza 1: Iskanje najnizje tocke");
  Serial.println("========================================");

  uint8_t pwmSpeed = speedToPWM(speedPercent);

  refMotionStartTime = millis();

  outputs.moveSpindleDown(pwmSpeed);

  // Posodobi display
  setNumberWithLength("nObrati", 0);
  setNumberWithLength("nCicleTime", 0);
  setNumberWithLength("nSpeed", speedPercent);
  // display.setNumber("xRevPerAngle", 0);
  setXFloatValue("xRevPerAngle", 0.0);

  setReferenceStatus(
    speedPercent == 50
    ? "REFERENCNI HOD 1/2 - 50%\rIskanje najnizje tocke..."
    : "REFERENCNI HOD 2/2 - 100%\rIskanje najnizje tocke..."
  );

  Debug.info("[Ref] Hod %u/2 (%u %%), faza 1A: iskanje najnizje tocke (S43)",
           static_cast<unsigned>(referencePass), static_cast<unsigned>(speedPercent));

}

/**
 * @brief Izvede funkcijo finishReferenceRun.
 */
void finishReferenceRun() {

  // Izracunaj cas trenutnega hoda
  float elapsedTime =
      (refEndTime - refStartTime) / 1000.0;

  Debug.info("[Ref] Hod %u/2 (%u %%) zakljucen: cas=%.2f s",
           static_cast<unsigned>(referencePass),
           static_cast<unsigned>(REFERENCE_SPEED_PERCENT), elapsedTime);

  Serial.println("========================================");
  Serial.print("REFERENCNI HOD ");
  Serial.print(referencePass);
  Serial.println(" ZAKLJUCEN");

  Serial.print("Hitrost: ");
  Serial.print(REFERENCE_SPEED_PERCENT);
  Serial.println("%");

  Serial.print("Cas: ");
  Serial.print(elapsedTime, 2);
  Serial.println(" s");

  Serial.println("========================================");

  // ==========================================
  // PRVI HOD - 50 %
  // ==========================================

  if (referencePass == 1) {

    elapsedTime50 = elapsedTime;

    Serial.println("Prvi hod zakljucen.");
    Serial.println("Samodejni zagon drugega hoda pri 100%...");

    referencePass = 2;

    // Začni drugi hod pri 100 %
    startReferencePass(100);

    return;
  }

  // ==========================================
  // DRUGI HOD - 100 %
  // ==========================================

  if (referencePass == 2) {

    elapsedTime100 = elapsedTime;

    Serial.println("Drugi hod zakljucen.");

    // Izračun časovne konstante
    calculateElapsedTimeRef(75);

    // ========================================
    // ZAKLJUCEK REFERENCNEGA HODA
    // ========================================

    refState = REF_IDLE;

    display.setButtonState("bRefStart", true);
    display.setText("bRefStart", "START");

    // Izracun statistike
    float angleRange = measuredMaxAngle - measuredMinAngle;

    revPerAngle =
        (refRevolutions > 0 && angleRange > 0.0)
        ? (float)refRevolutions / angleRange
        : 0.0;

    Serial.println("========================================");
    Serial.println("REFERENCNI HOD - OBA HODA ZAKLJUCENA");
    Serial.println("========================================");

    Serial.print("MIN kot: ");
    Serial.println(measuredMinAngle, 1);

    Serial.print("MAX kot: ");
    Serial.println(measuredMaxAngle, 1);

    Serial.print("Razpon: ");
    Serial.println(angleRange, 1);

    Serial.print("Stevilo obratov: ");
    Serial.println(refRevolutions);

    Serial.print("Obrati/stopinjo: ");
    Serial.println(revPerAngle, 1);

    Serial.print("Cas pri 50%: ");
    Serial.println(elapsedTime50, 2);

    Serial.print("Cas pri 100%: ");
    Serial.println(elapsedTime100, 2);

    Serial.print("Izracunani elapsedTime_ref: ");
    Serial.println(elapsedTime_ref, 2);

    Serial.println("========================================");

    // Posodobi display
    setNumberWithLength("nCicleTime", (int32_t)elapsedTime100);

    setXFloatValue("xRevPerAngle", revPerAngle);

    setXFloatValue("xMinAngle", measuredMinAngle);
    setXFloatValue("xMaxAngle", measuredMaxAngle);

    // Shrani kote v globalne spremenljivke
    display.setNumber(
      "pgModeOFF.gMinAngle",
      (int32_t)(measuredMinAngle * 10)
    );

    display.setNumber(
      "pgModeOFF.gMaxAngle",
      (int32_t)(measuredMaxAngle * 10)
    );

    Debug.process("[Ref] Razpon=%.1f, impulzi=%lu, %.1f obr/st", angleRange,
              static_cast<unsigned long>(refRevolutions), revPerAngle);
    Debug.process("[Ref] Cas pri 50%%: %.2f s", elapsedTime50);
    Debug.process("[Ref] Cas pri 100%%: %.2f s", elapsedTime100);
    Debug.process("[Ref] Izracunani elapsedTime_ref: %.2f s", elapsedTime_ref);

    // Shrani v Preferences
    preferences.begin("brus", false);

    preferences.putFloat("minAngle", measuredMinAngle);
    preferences.putFloat("maxAngle", measuredMaxAngle);

    // preferences.putUInt(
    //   "revPerAngle",
    //   (uint32_t)(revPerAngle * 10)
    // );

    preferences.putFloat("revPerAngleF", revPerAngle);

    preferences.putUInt(
      "cycleTime",
      (uint32_t)(elapsedTime100 * 10)
    );

    // Nova shranjevanja časov
    preferences.putFloat("time50", elapsedTime50);
    preferences.putFloat("time100", elapsedTime100);
    preferences.putFloat("timeRef", elapsedTime_ref);

    preferences.end();

    Debug.info("[Ref] Podatki shranjeni v NVS");
    
    // Posodobi globalne spremenljivke
    calibratedMinAngle = measuredMinAngle;
    calibratedMaxAngle = measuredMaxAngle;

    anglesCalibrated = true;
    timesCalibrated = areReferenceTimesValid();
    if (!timesCalibrated) {
      Debug.warning("Casi niso veljavni - ponovite referencni hod");
    }

    Serial.println("Podatki shranjeni v NVS");

    referenceRunCompleted = true;
    Debug.info("[Ref] KONEC: MIN kot=%.1f, MAX kot=%.1f, t50=%.2f s, t100=%.2f s",
           measuredMinAngle, measuredMaxAngle, elapsedTime50, elapsedTime100);

    setReferenceStatus(REFERENCE_COMPLETED_STATUS);

    // Zaporedje je zaključeno
    referencePass = 0;
  }
}

