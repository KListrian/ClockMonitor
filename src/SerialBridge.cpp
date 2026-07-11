#include "SerialBridge.h"

#include "ClockLogic.h"
#include "ConsoleUi.h"

// const unsigned long SERIAL_MONITOR_BAUD = 115200;
const unsigned long SERIAL_MONITOR_BAUD = 115200*2;

bool serialMonitorMode = false;

void startSerialMonitorMode()
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  Serial.print(F("\x1b[H\x1b[J"));
  Serial.println(F("\x1b[1;36mSerial Monitor\x1b[0m"));
  Serial.println(F("\x1b[90m----------------------------------------\x1b[0m"));
  Serial.println(F("USB Serial <-> pins 0(RX)/1(TX)"));
  Serial.println(F("Ctrl+C returns to clock"));
  Serial.println(F("Ctrl+R resets 6502"));
  Serial.println();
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
      Serial.println(F("R10 sent to reset 6502 from monitor"));
      delay(400);
      resetPinForCycles(10);
    }
    else
    {
      Serial1.write(c);
      if (c == '\r') Serial1.write(10);
    }
  }

  while (Serial1.available())
  {
    Serial.write(Serial1.read());
  }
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
