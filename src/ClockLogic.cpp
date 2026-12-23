#include "ClockLogic.h"

unsigned long frequency = 1000000;
uint8_t currentPrescalerBits = (1 << CS10);
uint16_t currentPrescalerValue = 1;
uint16_t currentCompareValue = 0;
volatile int toggleCount = 0;
const unsigned long LED_MIN_CLOCK_HZ = 1;
const unsigned long LED_MAX_CLOCK_HZ = 2000000UL;
const float LED_MIN_BLINK_HZ = 1.0f;
const float LED_MAX_BLINK_HZ = 100.0f;
const uint8_t RESET_LED_BLINKS = 3;
const unsigned long RESET_LED_BLINK_INTERVAL_MS = 150;
volatile bool isResetActive = false;
volatile bool running = false;
volatile TimedAction activeTimedAction = ACTION_NONE;
volatile TimedAction completedTimedAction = ACTION_NONE;
bool resetLedBlinkActive = false;
bool resetLedBlinkState = false;
uint8_t resetLedBlinkTransitionsRemaining = 0;
unsigned long lastResetLedBlinkMillis = 0;

void setupTimer(unsigned long freq)
{
  if (freq == 0) return;
  cli();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  TIMSK1 = 0;

  TCCR1A |= (1 << COM1A0);
  TCCR1B |= (1 << WGM12);

  const uint16_t prescalers[] = {1, 8, 64, 256, 1024};
  const uint8_t bits[] = {(1 << CS10), (1 << CS11), (1 << CS11) | (1 << CS10),
                          (1 << CS12), (1 << CS12) | (1 << CS10)};

  long compare = -1;
  currentPrescalerBits = 0;
  currentPrescalerValue = 0;

  for (uint8_t i = 0; i < 5; i++)
  {
    compare = (F_CPU / (2UL * prescalers[i] * freq)) - 1;
    if (compare >= 0 && compare <= 65535)
    {
      currentPrescalerBits = bits[i];
      currentPrescalerValue = prescalers[i];
      break;
    }
  }

  if (currentPrescalerBits != 0)
  {
    currentCompareValue = (uint16_t)compare;
    OCR1A = currentCompareValue;
  }
  sei();
}

void stopTimer()
{
  TCCR1B &= ~((1 << CS12) | (1 << CS11) | (1 << CS10));
  TIMSK1 &= ~(1 << OCIE1A);
  digitalWrite(LED_BUILTIN, LOW);
}

unsigned long getLedToggleIntervalMicros()
{
  unsigned long clampedFrequency = frequency;
  if (clampedFrequency < LED_MIN_CLOCK_HZ) clampedFrequency = LED_MIN_CLOCK_HZ;
  if (clampedFrequency > LED_MAX_CLOCK_HZ) clampedFrequency = LED_MAX_CLOCK_HZ;

  float position = (float)(clampedFrequency - LED_MIN_CLOCK_HZ) /
                   (float)(LED_MAX_CLOCK_HZ - LED_MIN_CLOCK_HZ);
  float blinkHz = LED_MIN_BLINK_HZ +
                  (position * (LED_MAX_BLINK_HZ - LED_MIN_BLINK_HZ));

  return (unsigned long)(500000.0f / blinkHz);
}

void startTimer(int pulses, TimedAction action)
{
  stopTimer();
  TCNT1 = 0;
  if (pulses > 0)
  {
    toggleCount = pulses * 2;
    activeTimedAction = action;
    TIMSK1 |= (1 << OCIE1A);
  }
  else
  {
    activeTimedAction = ACTION_NONE;
  }
  TCCR1B |= currentPrescalerBits;
}

void resetPinForCycles(int cycles)
{
  resetLedBlinkActive = true;
  resetLedBlinkState = true;
  resetLedBlinkTransitionsRemaining = (RESET_LED_BLINKS * 2) - 1;
  lastResetLedBlinkMillis = millis();
  digitalWrite(LED_BUILTIN, HIGH);

  isResetActive = true;
  toggleCount = cycles * 2;
  activeTimedAction = ACTION_RESET;
  digitalWrite(RESET_PIN, LOW);

  TCNT1 = 0;
  TIMSK1 |= (1 << OCIE1A);
  if (!(TCCR1B & 0x07))
  {
    TCCR1B |= currentPrescalerBits;
  }
}

ISR(TIMER1_COMPA_vect)
{
  if (toggleCount > 0)
  {
    toggleCount--;
    if (toggleCount == 0)
    {
      TIMSK1 &= ~(1 << OCIE1A);

      if (isResetActive)
      {
        digitalWrite(RESET_PIN, HIGH);
        isResetActive = false;
        if (!running) stopTimer();
      }
      else
      {
        stopTimer();
        running = false;
      }
      completedTimedAction = activeTimedAction;
      activeTimedAction = ACTION_NONE;
    }
  }
}

bool updateResetLedBlink()
{
  if (!resetLedBlinkActive)
  {
    return false;
  }

  unsigned long currentMillis = millis();
  if (currentMillis - lastResetLedBlinkMillis >= RESET_LED_BLINK_INTERVAL_MS)
  {
    lastResetLedBlinkMillis = currentMillis;
    resetLedBlinkState = !resetLedBlinkState;
    digitalWrite(LED_BUILTIN, resetLedBlinkState ? HIGH : LOW);

    if (resetLedBlinkTransitionsRemaining > 0)
    {
      resetLedBlinkTransitionsRemaining--;
    }

    if (resetLedBlinkTransitionsRemaining == 0 && !resetLedBlinkState)
    {
      resetLedBlinkActive = false;
    }
  }

  return resetLedBlinkActive;
}

int getToggleCountSnapshot()
{
  noInterrupts();
  int count = toggleCount;
  interrupts();
  return count;
}

TimedAction getCompletedTimedAction()
{
  noInterrupts();
  TimedAction action = completedTimedAction;
  completedTimedAction = ACTION_NONE;
  interrupts();
  return action;
}
