#include "Commands.h"

#include <Arduino.h>

#include "ClockLogic.h"
#include "ConsoleUi.h"
#include "SerialBridge.h"

void processCommand(char* buffer)
{
  if (buffer[0] == '\0') // Only Enter (empty command)
  {
    if (!running) // Pulse only if the clock is stopped
    {
      startTimer(1, ACTION_PULSE);
      snprintf(statusMessage, sizeof(statusMessage), "Pulse at %lu Hz", frequency);
      uiDirty = true;
    }
    else
    {
      uiDirty = true; // Redraw screen if Enter is pressed while running
    }
  }
  // Removed 'P'/'p' as a single pulse command. If clock is running and Enter is pressed, nothing happens.
  else if (buffer[0] == 'R' || buffer[0] == 'r')
  {
    int cycles = atoi(buffer + 1);
    if (cycles > 0)
    {
      resetPinForCycles(cycles);
      snprintf(statusMessage, sizeof(statusMessage), "Reset LOW for %d cycle(s)", cycles);
      uiDirty = true;
    }
    else
    {
      setStatus("Reset command needs a positive cycle count");
    }
  }
  else if (buffer[0] == 'B' || buffer[0] == 'b')
  {
    int count = atoi(buffer + 1);
    if (count > 0)
    {
      running = false;
      startTimer(count, ACTION_BURST);
      snprintf(statusMessage, sizeof(statusMessage), "Burst of %d pulse(s) at %lu Hz", count, frequency);
      uiDirty = true;
    }
    else
    {
      setStatus("Burst command needs a positive pulse count");
    }
  }
  else if (isdigit(buffer[0]) || buffer[0] == '.' || buffer[0] == 'F' || buffer[0] == 'f')
  {
    char* numStart = (isdigit(buffer[0]) || buffer[0] == '.') ? buffer : buffer + 1;
    float val = atof(numStart);

    for (uint8_t i = 0; buffer[i] != '\0'; i++)
    {
      char low = tolower(buffer[i]);
      if (low == 'k') { val *= 1000.0f; break; }
      if (low == 'm') { val *= 1000000.0f; break; }
    }

    unsigned long newFreq = (unsigned long)(val + 0.5f);

    if (newFreq > 0 && newFreq <= 8000000)
    {
      frequency = newFreq;
      setupTimer(frequency);

      if (running)
      {
        startTimer(0);
        snprintf(statusMessage, sizeof(statusMessage), "Frequency updated: %lu Hz", frequency);
      }
      else
      {
        snprintf(statusMessage, sizeof(statusMessage), "Frequency set: %lu Hz", frequency);
      }
      uiDirty = true;
    }
    else
    {
      setStatus("Frequency must be from 1 Hz to 8 MHz");
    }
  }
  else if (buffer[0] == 'S' || buffer[0] == 's')
  {
    stopTimer();
    running = false;
    setStatus("Stopped");
  }
  else if (buffer[0] == 'G' || buffer[0] == 'g')
  {
    running = true;
    startTimer(0);
    snprintf(statusMessage, sizeof(statusMessage), "Running at %lu Hz", frequency);
    uiDirty = true;
  }
  else if (buffer[0] == 'H' || buffer[0] == 'h')
  {
    printHelp();
  }
  else if ((buffer[0] == 'L' || buffer[0] == 'l') &&
           (buffer[1] == 'F' || buffer[1] == 'f') &&
           buffer[2] == '\0')
  {
    bool implicitLfEnabled = toggleImplicitLfInEveryCr();
    setStatus(implicitLfEnabled ? "Implicit LF in every CR enabled" : "Implicit LF in every CR disabled");
  }
  else if (buffer[0] == 'M' || buffer[0] == 'm')
  {
    bool convertToUppercase = buffer[1] == ' ' &&
                              (buffer[2] == 'C' || buffer[2] == 'c');
    startSerialMonitorMode(convertToUppercase);
  }
  else
  {
    setStatus("Unknown, try G, S, F1000, B10, R4, M, M C, LF, or H");
  }
}
