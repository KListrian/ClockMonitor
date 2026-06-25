#include "SerialBridge.h"

#include "ClockLogic.h"
#include "ConsoleUi.h"

const unsigned long SERIAL_MONITOR_BAUD = 115200;

bool serialMonitorMode = false;

void startSerialMonitorMode()
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  Serial.print(F("\x1b[H\x1b[J"));
  Serial.println(F("\x1b[1;36mSerial Monitor\x1b[0m"));
  Serial.println(F("\x1b[90m----------------------------------------\x1b[0m"));
  Serial.println(F("USB Serial <-> pins 0(RX)/1(TX)."));
  Serial.println(F("Ctrl+C returns to clock, Ctrl+R resets 6502."));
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
      resetPinForCycles(10);
      Serial.println(F("\r\nR10 sent to reset 6502 from monitor"));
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
  Serial.println(F("\x1b[1;36mC64 Monitor\x1b[0m"));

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

    Serial.print(F("\x1b[H\x1b[?25l"));
    for (int l = 0; l < 25; l++)
    {
        for (int c = 0; c < 40; c++)
        {
            Serial.write(Serial1.read());
        }
        Serial.write('\n');
        Serial.write('\r');
    }
  }
}
