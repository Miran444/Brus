#include <Arduino.h>
#include <DebugSerial.h>
#include <Preferences.h>
#include "preferences_data.h"
#include "reference_run.h"

/**
 * @brief Izvede funkcijo loadDataFromPreferences.
 */
void loadDataFromPreferences() {
  preferences.begin("brus", true); // Read-only mode
  
  savedAngleStart = preferences.getFloat("angleStart", 0.0);
  savedAngleStop = preferences.getFloat("angleStop", 0.0);
  
  // Naloži kalibrirane min/max kote iz referenčnega hoda
  calibratedMinAngle = preferences.getFloat("minAngle", 0.0);
  calibratedMaxAngle = preferences.getFloat("maxAngle", 0.0);
  
  // Naloži AS5600 nastavitve
  as5600DirCW = preferences.getBool("as5600DirCW", true);  // Privzeto CW
  as5600AngleOffset = preferences.getFloat("as5600Offset", 0.0);
    
  // Naloži hitrosti vretena
  speedZacetni = preferences.getUChar("speedZacetni", 90);
  speedSredina = preferences.getUChar("speedSredina", 75);
  speedKoncni = preferences.getUChar("speedKoncni", 85);
  speedRocno = preferences.getUChar("speedRocno", 80);
  
  // Naloži referenčne obrate na stopinjo
  // uint32_t revPerAngleScaled = preferences.getUInt("revPerAngle", 0);
  // revPerAngle = (float)revPerAngleScaled / 10.0;  // Shranjeno kot × 10

  revPerAngle = preferences.getFloat("revPerAngleF", 0.0);

  elapsedTime50 = preferences.getFloat("time50", 0.0);
  elapsedTime100 = preferences.getFloat("time100", 0.0);
  elapsedTime_ref = preferences.getFloat("timeRef", 0.0);

  preferences.end();
  
  // Preveri ali sta kota nastavljena
  if (savedAngleStart > 0.0 && savedAngleStop > 0.0) {
    anglesConfigured = true;
    Serial.println("Shranjeni koti naloženi iz NVS:");
    Serial.print("  Start: ");
    Serial.print(savedAngleStart, 1);
    Serial.println("°");
    Serial.print("  Stop: ");
    Serial.print(savedAngleStop, 1);
    Serial.println("°");
    
    // Opomba: xAngleStart in xAngleStop se pošiljata pri preklopu na stran kjer obstajata
    // display.setAngleRange() ni več potrebna
  } else {
    anglesConfigured = false;
    Serial.println("Koti niso nastavljeni - uporabite bSave za nastavitev");
  }
  
  // Preveri ali je kalibracija opravljena
  if (calibratedMinAngle > 0.0 && calibratedMaxAngle > 0.0 && calibratedMaxAngle > calibratedMinAngle) {
    anglesCalibrated = true;
    Serial.println("Kalibrirani limiti naloženi iz NVS:");
    Serial.print("  Min: ");
    Serial.print(calibratedMinAngle, 1);
    Serial.println("°");
    Serial.print("  Max: ");
    Serial.print(calibratedMaxAngle, 1);
    Serial.println("°");
  } else {
    anglesCalibrated = false;
    Debug.warning("Kalibracija ni opravljena - uporabite referencni hod");
  }

  // Preveri ali so časi referenčnega hoda veljavni
  timesCalibrated = areReferenceTimesValid();
  if (timesCalibrated) {
    Serial.println("Časi referenčnega hoda naloženi iz NVS:");
    Serial.print("  Pri 50%: ");
    Serial.print(elapsedTime50, 1);
    Serial.println(" s");
    Serial.print("  Pri 100%: ");
    Serial.print(elapsedTime100, 1);
    Serial.println(" s");
    Serial.print("  Ocena (timeRef): ");
    Serial.print(elapsedTime_ref, 1);
    Serial.println(" s");
  } else {
    Debug.warning("Casi niso veljavni - izvedite referencni hod");
  }
  
  Serial.println("Hitrosti naložene iz NVS:");
  Serial.print("  Začetni: ");
  Serial.print(speedZacetni);
  Serial.println("%");
  Serial.print("  Sredina: ");
  Serial.print(speedSredina);
  Serial.println("%");
  Serial.print("  Končni: ");
  Serial.print(speedKoncni);
  Serial.println("%");
  Serial.print("  Ročno: ");
  Serial.print(speedRocno);
  Serial.println("%");
  
  if (revPerAngle > 0.0) {
    Serial.print("  RevPerAngle: ");
    Serial.print(revPerAngle, 1);
    Serial.println(" obr/°");
  } else {
    Debug.warning("RevPerAngle ni nastavljen - izvedite referencni hod");
  }
}

/**
 * @brief Izvede funkcijo saveAnglesToPreferences.
 */
void saveAnglesToPreferences() {
  preferences.begin("brus", false); // Read-write mode
  
  preferences.putFloat("angleStart", savedAngleStart);
  preferences.putFloat("angleStop", savedAngleStop);
  
  preferences.end();
  
  Serial.println("Koti shranjeni v NVS (Non-Volatile Storage)");
}

/**
 * @brief Izvede funkcijo clearAnglesFromPreferences.
 */
void clearAnglesFromPreferences() {
  preferences.begin("brus", false); // Read-write mode
  
  preferences.clear(); // Briše vse shranjene vrednosti
  
  preferences.end();
  
  Serial.println("Vsi shranjeni podatki izbrisani iz NVS");
}

/**
 * @brief Izvede funkcijo saveSpeedsToPreferences.
 */
void saveSpeedsToPreferences() {
  preferences.begin("brus", false); // Read-write mode
  
  preferences.putUChar("speedZacetni", speedZacetni);
  preferences.putUChar("speedSredina", speedSredina);
  preferences.putUChar("speedKoncni", speedKoncni);
  preferences.putUChar("speedRocno", speedRocno);
  
  preferences.end();
  
  Serial.println("Hitrosti shranjene v NVS");
  Serial.print("  Začetni: ");
  Serial.print(speedZacetni);
  Serial.println("%");
  Serial.print("  Sredina: ");
  Serial.print(speedSredina);
  Serial.println("%");
  Serial.print("  Končni: ");
  Serial.print(speedKoncni);
  Serial.println("%");
  Serial.print("  Ročno: ");
  Serial.print(speedRocno);
  Serial.println("%");
}

