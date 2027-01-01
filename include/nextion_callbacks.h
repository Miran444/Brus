#ifndef NEXTION_CALLBACKS_H
#define NEXTION_CALLBACKS_H

#include <Arduino.h>
#include "config.h"
#include "auto_cycle.h"
#include "idle_display.h"
#include "reference_run.h"

enum AngleSettingMode {
  ANGLE_IDLE = 0,
  ANGLE_SET_START = 1,
  ANGLE_SET_STOP = 2,
  ANGLE_READY_TO_SAVE = 3
};

extern uint8_t currentPage;
extern bool s1PageChangePending;
extern bool systemReady;
extern bool emergencyStopActive;
extern bool emergencyStopPageFallback;
extern S1Mode lastS1Mode;
extern bool anglesConfigured;
extern bool anglesCalibrated;
extern bool anglesChanged;
extern bool brusActive;
extern bool pnevActive;
extern bool bGorPressed;
extern bool bDolPressed;
extern bool autoModeActive;
extern bool referenceStopPending;
extern int16_t receivedID5;
extern int16_t receivedID6;
extern float savedAngleStart;
extern float savedAngleStop;
extern float tempAngleStart;
extern float tempAngleStop;
extern uint8_t speedZacetni;
extern uint8_t speedSredina;
extern uint8_t speedKoncni;
extern uint8_t speedRocno;
extern bool as5600DirCW;
extern unsigned long lastMagnetCalUpdate;
extern AngleSettingMode angleSettingMode;

extern String lastStatusPg2Cache;
extern String lastStatusPg5Cache;
extern String lastPomikStatusCache;
extern String lastCikliText;
extern String lastKamenText;
extern String lastCilinderText;
extern String lastStatusPg3;
extern String lastBStartText;
extern bool lastBStartEnabled;

extern IdleDisplayTimer idleDisplayTimer;
extern AutoCycle autoCycle;

void handleTouchPress(uint8_t componentId);
void handleTouchRelease(uint8_t componentId);
void handleStringData(const String& data);
void showEmergencyStopStatus();
void resetXFloatCache();
void setNumberWithLength(const char* objName, int32_t value);
void setXFloatValue(const char* objName, float value);
void updateAutoModeReadiness();
void updatePage7AngleDisplay();
void updateMagnetCalibrationDisplay(bool forceUpdate);
void saveSpeedsToPreferences();
void processSavedAngles();
bool startAutoCycleFromRequest();

void onNextionTouch(uint8_t pageId, uint8_t componentId, bool isPress);
void onNextionPageChange(uint8_t pageId);
void onNextionString(const String& data);
void onNextionNumeric(int32_t value);
void handlePageChange(uint8_t newPage);

#endif
