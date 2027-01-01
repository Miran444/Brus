#ifndef REFERENCE_RUN_H
#define REFERENCE_RUN_H

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

enum ReferenceState {
  REF_IDLE = 0,
  REF_FIND_MIN_DOWN = 1,
  REF_FIND_MIN_UP = 2,
  REF_FIND_MAX = 3,
  REF_RETURN_WAIT = 4,
  REF_RETURN_MAX = 5,
  REF_ERROR = 6
};

extern ReferenceState refState;
extern uint8_t referencePass;
extern uint8_t REFERENCE_SPEED_PERCENT;
extern float elapsedTime50;
extern float elapsedTime100;
extern float elapsedTime_ref;
extern bool timesCalibrated;
extern float refTimeSlope;
extern float refTimeOffset;
extern bool referenceRunCompleted;
extern const char* const REFERENCE_COMPLETED_STATUS;
extern float measuredMinAngle;
extern float measuredMaxAngle;
extern float startMeasurementAngle;
extern uint32_t refStartTime;
extern uint32_t refEndTime;
extern uint32_t refMotionStartTime;
extern uint32_t refReturnStartTime;
extern float refAngleAtS46;
extern uint32_t refRevolutions;
extern uint32_t lastRevCount;
extern String lastStatusPg5Cache;
extern bool referenceStopPending;

extern float calibratedMinAngle;
extern float calibratedMaxAngle;
extern bool anglesCalibrated;
extern float revPerAngle;
extern float as5600AngleOffset;

class BrusInputs;
class BrusOutputs;
class AS5600;
class NextionDisplay;

extern BrusInputs inputs;
extern BrusOutputs outputs;
extern AS5600 angleSensor;
extern NextionDisplay display;

extern Preferences preferences;

void setNumberWithLength(const char* objName, int32_t value);
void setXFloatValue(const char* objName, float value);
uint8_t speedToPWM(uint8_t percent);
void setReferenceStatus(const char* status);

void startReferenceRun();
void updateReferenceRun();
void calculateElapsedTimeRef(uint8_t speedPercent);
void startReferencePass(uint8_t speedPercent);
void finishReferenceRun();
void failReferenceReturn(const char* message);
bool isReferenceRunActive();
bool areReferenceTimesValid();

#define ANGLE_TOLERANCE 0.5

#endif
