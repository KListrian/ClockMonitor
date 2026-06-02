#pragma once

#include <Arduino.h>

const uint8_t OC1A_PIN = 9;
const uint8_t RESET_PIN = 8;

enum TimedAction : uint8_t
{
  ACTION_NONE,
  ACTION_PULSE,
  ACTION_BURST,
  ACTION_RESET
};

extern unsigned long frequency;
extern uint16_t currentPrescalerValue;
extern uint16_t currentCompareValue;
extern volatile bool isResetActive;
extern volatile bool running;

void setupTimer(unsigned long freq);
void stopTimer();
unsigned long getLedToggleIntervalMicros();
void startTimer(int pulses = 0, TimedAction action = ACTION_NONE);
void resetPinForCycles(int cycles);
bool updateResetLedBlink();
int getToggleCountSnapshot();
TimedAction getCompletedTimedAction();
