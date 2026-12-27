#include "SerialBridge.h"

#include "ClockLogic.h"
#include "ConsoleUi.h"

//const unsigned long SERIAL_MONITOR_BAUD = 115200;
const unsigned long SERIAL_MONITOR_BAUD = 200000;
const unsigned long HALF_DUPLEX_TURNAROUND_US = 200;
const uint8_t USB_TO_TARGET_BUFFER_SIZE = 64;

bool serialMonitorMode = false;
static bool uppercaseMode = false;
static bool implicitLfInEveryCr = false;
static bool suppressNextTargetLf = false;

static char usbToTargetBuffer[USB_TO_TARGET_BUFFER_SIZE];
static bool usbToTargetBackspaceBuffer[USB_TO_TARGET_BUFFER_SIZE];
static uint8_t usbToTargetHead = 0;
static uint8_t usbToTargetTail = 0;
static unsigned long lastTargetReceiveMicros = 0;
static bool echoPending = false;
static char expectedEcho = 0;
static bool suppressBackspaceEcho = false;
// A terminal Enter is sent to the target as CR. Some targets echo it as
// CR+LF, so suppress the second CR from the echo.
static bool echoedCarriageReturnPendingLf = false;

static bool queueUsbToTarget(char c)
{
  bool isBackspace = c == '\b' || c == 0x7f;
  if (isBackspace)
  {
    c = '_';
  }

  if (uppercaseMode && c >= 'a' && c <= 'z')
  {
    c = c - 'a' + 'A';
  }

  uint8_t nextHead = (usbToTargetHead + 1) % USB_TO_TARGET_BUFFER_SIZE;
  if (nextHead == usbToTargetTail)
  {
    return false;
  }

  usbToTargetBuffer[usbToTargetHead] = c;
  usbToTargetBackspaceBuffer[usbToTargetHead] = isBackspace;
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
      echoedCarriageReturnPendingLf = (expectedEcho == '\r');
      continue;
    }

    echoPending = false;

    if (suppressBackspaceEcho && c == '_')
    {
      suppressBackspaceEcho = false;
      continue;
    }

    if (echoedCarriageReturnPendingLf)
    {
      echoedCarriageReturnPendingLf = false;
      if (c == '\r')
      {
        continue;
      }
    }

    if (suppressNextTargetLf && c == '\n')
    {
      suppressNextTargetLf = false;
      continue;
    }

    suppressNextTargetLf = false;
    Serial.write(c);
    if (implicitLfInEveryCr && c == '\r')
    {
      Serial.write('\n');
      suppressNextTargetLf = true;
    }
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
  bool isBackspace = usbToTargetBackspaceBuffer[usbToTargetTail];
  echoPending = true;
  suppressBackspaceEcho = isBackspace;
  Serial1.write(expectedEcho);
  usbToTargetTail = (usbToTargetTail + 1) % USB_TO_TARGET_BUFFER_SIZE;
  Serial1.flush();
}

void startSerialMonitorMode(bool convertToUppercase)
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  uppercaseMode = convertToUppercase;
  usbToTargetHead = 0;
  usbToTargetTail = 0;
  echoPending = false;
  suppressBackspaceEcho = false;
  echoedCarriageReturnPendingLf = false;
  suppressNextTargetLf = false;
  lastTargetReceiveMicros = micros();
  Serial.print(F("\x1b[H\x1b[J"));
  Serial.print(F("\x1b[1;36mSerial Monitor\x1b[0m\r\n"));
  Serial.print(F("\x1b[90m-------------------------------\x1b[0m\r\n"));
  Serial.print(F("USB Serial <-> pins 0(RX)/1(TX)\r\n"));
  if (uppercaseMode)
  {
    Serial.print(F("Uppercase conversion: a-z -> A-Z\r\n"));
  }
  Serial.print(F("Implicit LF in every CR: "));
  Serial.print(implicitLfInEveryCr ? F("ON\r\n") : F("OFF\r\n"));
  Serial.print(F("Ctrl+Z returns to clock\r\n"));
  Serial.print(F("Ctrl+R resets 6502\r\n"));
  Serial.print(F("\r\n"));
  serialMonitorMode = true;
}

bool toggleImplicitLfInEveryCr()
{
  implicitLfInEveryCr = !implicitLfInEveryCr;
  return implicitLfInEveryCr;
}

bool isImplicitLfInEveryCrEnabled()
{
  return implicitLfInEveryCr;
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

    if (c == 26) // Ctrl+Z
    {
      returnToClockMode();
      return;
    }
    else if (c == 18) // Ctrl+R
    {
      Serial.print(F("Reset 10 cycles sent to 6502 from monitor\r\n"));
      delay(120);
      resetPinForCycles(10);
    }
    else if (c == '\b' || c == 0x7f)
    {
      Serial.print(F("\b \b"));
      queueUsbToTarget(c);
    }
    else
    {
      queueUsbToTarget(c);
    }
  }

  forwardTargetToUsb();
  forwardQueuedUsbToTarget();
}
