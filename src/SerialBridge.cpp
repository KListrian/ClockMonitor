#include "SerialBridge.h"

#include "ClockLogic.h"
#include "ConsoleUi.h"

const unsigned long SERIAL_MONITOR_BAUD = 115200;

bool serialMonitorMode = false;
char monitorInput[16];
uint8_t monitorInputIdx = 0;
bool monitorCommandActive = false;

void startSerialMonitorMode()
{
  Serial1.begin(SERIAL_MONITOR_BAUD);
  monitorInputIdx = 0;
  monitorInput[0] = '\0';
  monitorCommandActive = false;
  Serial.print(F("\x1b[H\x1b[J"));
  Serial.println(F("\x1b[1;36mSerial Monitor Mode\x1b[0m"));
  Serial.println(F("\x1b[90m----------------------------------------\x1b[0m"));
  Serial.println(F("Forwarding USB Serial <-> pins 0(RX)/1(TX)."));
  Serial.println(F("Commands: @clock returns to clock console, @reset sends R10."));
  Serial.println();
  serialMonitorMode = true;
}

void returnToClockMode()
{
  serialMonitorMode = false;
  Serial1.end();
  monitorInputIdx = 0;
  monitorInput[0] = '\0';
  monitorCommandActive = false;
  setStatus("Returned from serial monitor mode");
}

void forwardMonitorInput(char lineEnding = '\0')
{
  for (uint8_t i = 0; i < monitorInputIdx; i++)
  {
    Serial1.write(monitorInput[i]);
  }

  if (lineEnding != '\0')
  {
    Serial1.write(lineEnding);
  }

  monitorInputIdx = 0;
  monitorInput[0] = '\0';
  monitorCommandActive = false;
}

void runSerialMonitorMode()
{
  while (Serial.available())
  {
    char c = Serial.read();

    if (!monitorCommandActive)
    {
      if (c == '@')
      {
        Serial.write(c);
        monitorCommandActive = true;
        monitorInputIdx = 0;
        monitorInput[monitorInputIdx++] = c;
        monitorInput[monitorInputIdx] = '\0';
      }
      else
      {
        Serial1.write(c);
        if (c=='\r') Serial1.write(10);
      }
      continue;
    }

    if (c == '\n' || c == '\r')
    {
      Serial.write(c);
      
      monitorInput[monitorInputIdx] = '\0';
      if (strcmp(monitorInput, "@clock") == 0)
      {
        returnToClockMode();
        return;
      }
      if (strcmp(monitorInput, "@reset") == 0)
      {
        resetPinForCycles(10);
        Serial.write(10);                       // LF is enoug since CR is sent viwth Serial.write(c) above
        monitorInputIdx = 0;
        monitorInput[0] = '\0';
        monitorCommandActive = false;
        return;
      }
      forwardMonitorInput(c);
    }
    else if (monitorInputIdx < sizeof(monitorInput) - 1)
    {
      Serial.write(c);
      monitorInput[monitorInputIdx++] = c;
      monitorInput[monitorInputIdx] = '\0';
    }
    else
    {
      forwardMonitorInput();
      Serial1.write(c);
    }
  }

  while (Serial1.available())
  {
    Serial.write(Serial1.read());
  }
}
