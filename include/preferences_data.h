#ifndef PREFERENCES_DATA_H
#define PREFERENCES_DATA_H

#include <Arduino.h>
#include <Preferences.h>

extern Preferences preferences;

extern float savedAngleStart;
extern float savedAngleStop;
extern bool anglesConfigured;
extern float calibratedMinAngle;
extern float calibratedMaxAngle;
extern bool anglesCalibrated;
extern bool as5600DirCW;
extern float as5600AngleOffset;
extern uint8_t speedZacetni;
extern uint8_t speedSredina;
extern uint8_t speedKoncni;
extern uint8_t speedRocno;
extern float revPerAngle;
extern float elapsedTime50;
extern float elapsedTime100;
extern float elapsedTime_ref;
extern bool timesCalibrated;

void loadDataFromPreferences();
void saveAnglesToPreferences();
void clearAnglesFromPreferences();
void saveSpeedsToPreferences();

#endif
