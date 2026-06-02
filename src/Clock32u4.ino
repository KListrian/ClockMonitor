#include <Arduino.h>

#include "ClockLogic.h"
#include "Commands.h"
#include "ConsoleUi.h"
#include "SerialBridge.h"

/*
  OC1A Frequency Generator (ATmega32U4)
  Clock: Pin 9 | Reset: Pin 8
  ANSI terminal UI over Serial.
  Commands: F[Hz], G(o), S(top), P(ulse), B[count], R[cycles], M(onitor), H(elp)
*/

unsigned long lastLedToggleMicros = 0;
unsigned long startupMillis = 0;
bool startupResetSent = false;
const unsigned long STARTUP_RESET_DELAY_MS = 3000;
const int STARTUP_RESET_CYCLES = 10;

void setup()
{
  pinMode(OC1A_PIN, OUTPUT);
  pinMode(RESET_PIN, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(RESET_PIN, HIGH);
  digitalWrite(LED_BUILTIN, LOW);
  Serial.begin(115200);
  setupTimer(frequency);
  running = true;
  startTimer(0);
  startupMillis = millis();
  setStatus("Clock running. Startup R10 pending");
}

void loop()
{
  static char buffer[16];
  static uint8_t idx = 0;
  static char lastChar = 0;

  if (!startupResetSent && millis() - startupMillis >= STARTUP_RESET_DELAY_MS)
  {
    resetPinForCycles(STARTUP_RESET_CYCLES);
    startupResetSent = true;
    setStatus("Startup R10 sent");
  }

  if (updateResetLedBlink())
  {
    return;
  }

  if (serialMonitorMode)
  {
    runSerialMonitorMode();
    return;
  }

  while (Serial.available())
  {
    char c = Serial.read();
    if (c == '\n' || c == '\r')
    {
      if (!(c == '\n' && lastChar == '\r'))
      {
        buffer[idx] = '\0';
        processCommand(buffer);
        idx = 0;
        buffer[0] = '\0';
      }
    }
    else if (c == '\b' || c == 127)
    {
      if (idx > 0)
      {
        idx--;
        buffer[idx] = '\0';
        Serial.print(F("\b \b"));
      }
    }
    else if (idx < sizeof(buffer) - 1)
    {
      buffer[idx++] = c;
      buffer[idx] = '\0';
      Serial.print(c);
    }
    lastChar = c;
  }

  if (running)
  {
    unsigned long currentMicros = micros();
    unsigned long ledToggleIntervalMicros = getLedToggleIntervalMicros();
    if (currentMicros - lastLedToggleMicros >= ledToggleIntervalMicros)
    {
      lastLedToggleMicros = currentMicros;
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
    }
  }
  else if (digitalRead(LED_BUILTIN) == HIGH)
  {
    digitalWrite(LED_BUILTIN, LOW);
  }

  TimedAction completedAction = getCompletedTimedAction();
  if (completedAction == ACTION_BURST)
  {
    setStatus("Burst complete");
  }
  else if (completedAction == ACTION_RESET)
  {
    setStatus("Reset complete");
  }

  if (uiDirty)
  {
    drawUi(buffer);
  }
}
