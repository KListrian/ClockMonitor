#include "SerialBridge.h"

#include "ClockLogic.h"
#include "ConsoleUi.h"

//const unsigned long SERIAL_MONITOR_BAUD = 115200;
const unsigned long SERIAL_MONITOR_BAUD = 200000;
const unsigned long HALF_DUPLEX_TURNAROUND_US = 200;
const uint8_t USB_TO_TARGET_BUFFER_SIZE = 64;

bool serialMonitorMode = false;

static char usbToTargetBuffer[USB_TO_TARGET_BUFFER_SIZE];
static uint8_t usbToTargetHead = 0;
static uint8_t usbToTargetTail = 0;
static unsigned long lastTargetReceiveMicros = 0;
static bool echoPending = false;
static char expectedEcho = 0;

static bool queueUsbToTarget(char c)
{
  uint8_t nextHead = (usbToTargetHead + 1) % USB_TO_TARGET_BUFFER_SIZE;
  if (nextHead == usbToTargetTail)
  {
    return false;
  }

  usbToTargetBuffer[usbToTargetHead] = c;
  usbToTargetHead = nextHead;
  return true;
}

static bool targetCanTransmit()
{
  return usbToTargetHead != usbToTargetTail &&
         !Serial1.available() &&
         micros() - lastTargetReceiveMicros >= HALF_DUPLEX_TURNAROUND_US;
}

static void forwardTargetToUsb()
{
  while (Serial1.available())
  {
    char c = Serial1.read();
    lastTargetReceiveMicros = micros();

    if (echoPending && c == expectedEcho)
    {
      echoPending = false;
      continue;
    }

    echoPending = false;
    Serial.write(c);
  }
}

static void forwardQueuedUsbToTarget()
{
  if (!targetCanTransmit())
  {
    return;
  }

  // Send one byte, then wait for the UART to be physically idle before
  // allowing the target to take the half-duplex link back.
  expectedEcho = usbToTargetBuffer[usbToTargetTail];
  echoPending = true;
  Serial1.write(expectedEcho);
  usbToTargetTail = (usbToTargetTail + 1) % USB_TO_TARGET_BUFFER_SIZE;
  Serial1.flush();
}

void startSerialMonitorMode()
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  usbToTargetHead = 0;
  usbToTargetTail = 0;
  echoPending = false;
  lastTargetReceiveMicros = micros();
  Serial.print(F("\x1b[H\x1b[J"));
  Serial.print(F("\x1b[1;36mSerial Monitor\x1b[0m\r"));
  Serial.print(F("\x1b[90m----------------------------------------\x1b[0m\r"));
  Serial.print(F("USB Serial <-> pins 0(RX)/1(TX)\r"));
  Serial.print(F("Ctrl+C returns to clock\r"));
  Serial.print(F("Ctrl+R resets 6502\r"));
  Serial.print(F("\r"));
  serialMonitorMode = true;
}

void returnToClockMode()
{
  serialMonitorMode = false;
  Serial1.end();
  setStatus("Returned from serial monitor mode");
}

void runSerialMonitorMode()
{
  while (Serial.available())
  {
    char c = Serial.read();

    if (c == 3) // Ctrl+C
    {
      returnToClockMode();
      return;
    }
    else if (c == 18) // Ctrl+R
    {
      Serial.print(F("R10 sent to reset 6502 from monitor\r"));
      delay(400);
      resetPinForCycles(10);
    }
    else
    {
      queueUsbToTarget(c);
//      if (c == '\r') queueUsbToTarget(10);
    }
  }

  forwardTargetToUsb();
  forwardQueuedUsbToTarget();
}

void runC64Mode()
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  Serial.print(F("\x1b[H\x1b[J"));
//  Serial.println(F("\x1b[1;36mC64 Monitor\x1b[0m"));

  int charCount = 0;

  while (1)
  {
    while (Serial.available())
    {
      char c = Serial.read();

      if (c == 3)               // Ctrl+C
      {
        returnToClockMode();
        return;
      }
      else if (c == 18)         // Ctrl+R
      {
        resetPinForCycles(10);
      }
      else
      {
        Serial1.write(c);
      }
    }

    charCount = 0;
    while (Serial1.available() && (charCount < 1000) )
    {
      char ch = Serial1.read();
      Serial.write(ch);
      charCount++;
    }
  }
}
