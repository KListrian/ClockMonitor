#include "ConsoleUi.h"

#include "ClockLogic.h"

char statusMessage[64] = "Ready";
bool uiDirty = true;

void setStatus(const char* message)
{
  strncpy(statusMessage, message, sizeof(statusMessage) - 1);
  statusMessage[sizeof(statusMessage) - 1] = '\0';
  uiDirty = true;
}

void formatFrequency(char* out, size_t outSize, unsigned long hz)
{
  if (hz >= 1000000UL)
  {
    snprintf(out, outSize, "%lu.%03lu MHz", hz / 1000000UL, (hz % 1000000UL) / 1000UL);
  }
  else if (hz >= 1000UL)
  {
    snprintf(out, outSize, "%lu.%03lu kHz", hz / 1000UL, hz % 1000UL);
  }
  else
  {
    snprintf(out, outSize, "%lu Hz", hz);
  }
}

void printHelp()
{
  setStatus("Help displayed");
}

void drawUi(const char* input)
{
  char freqText[18];
  formatFrequency(freqText, sizeof(freqText), frequency);
  int pendingToggles = getToggleCountSnapshot();

  // Hide cursor during draw to prevent flickering
  Serial.print(F("\x1b[H\x1b[J\x1b[?25l"));
  Serial.println(F("\x1b[1;36mClock32u4 ANSI Console V1.1\x1b[0m"));
  Serial.println(F("\x1b[90m----------------------------------------\x1b[0m"));

  Serial.print(F(" Output  : \x1b[1mPin "));
  Serial.print(OC1A_PIN);
  Serial.println(F("\x1b[0m OC1A"));

  Serial.print(F(" Reset   : Pin "));
  Serial.print(RESET_PIN);
  Serial.print(F(" "));
  Serial.println(isResetActive ? F("\x1b[1;31mLOW\x1b[0m") : F("\x1b[32mHIGH\x1b[0m"));

  Serial.print(F(" State   : "));
  Serial.println(running ? F("\x1b[1;32mRUNNING\x1b[0m") : F("\x1b[33mSTOPPED\x1b[0m"));

  Serial.print(F(" Freq    : \x1b[1m"));
  Serial.print(freqText);
  Serial.print(F("\x1b[0m  ("));
  Serial.print(frequency);
  Serial.println(F(" Hz)"));

  Serial.print(F(" Timer   : OCR1A="));
  Serial.print(currentCompareValue);
  Serial.print(F(" prescaler="));
  Serial.println(currentPrescalerValue);

  Serial.print(F(" Pending : "));
  Serial.print(pendingToggles / 2);
  Serial.println(F(" cycle(s)"));

  Serial.println(F("\x1b[90m----------------------------------------\x1b[0m"));
  Serial.println(F("\x1b[1mCommands\x1b[0m"));
  Serial.println(F("  G start    S stop     Enter/P pulse"));
  Serial.println(F("  F1000      2.5k       1m")); // This line seems to be a typo in the original, should be F1000, F2.5k, F1m
  Serial.println(F("  B10 burst  R4 reset   M serial monitor"));
  Serial.println(F("  H redraw"));
  Serial.println();

  Serial.print(F("\x1b[1;37mStatus:\x1b[0m "));
  Serial.println(statusMessage);
  Serial.println();
  Serial.print(F("\x1b[1;36m>\x1b[0m "));
  Serial.print(input);

  // Restore cursor visibility
  Serial.print(F("\x1b[?25h"));
  uiDirty = false;
}
