#include "C64Mode.h"
#include <Arduino.h>
#include "ConsoleUi.h"

void runC64TextMode()
{
  char screen[1000];
  memset(screen, ' ', 1000);
  int pos = 0;

  // Initialize Serial1 to receive the 1000-byte screen data
  Serial1.begin(115200);

  // Clear screen and home cursor
  Serial.print(F("\x1b[2J\x1b[H\x1b[?25l"));

  while (true)
  {
    // Check for exit command from USB Serial
    if (Serial.available())
    {
      char c = Serial.read();
      if (c == 'q' || c == 'Q')
      {
        Serial.print(F("\x1b[?25h"));
        Serial1.end();
        setStatus("Returned from C64 mode");
        return;
      }
    }

    // Read incoming bytes from Serial1 into the flat 1000-byte buffer
    while (Serial1.available())
    {
      screen[pos] = Serial1.read();
      pos = (pos + 1) % 1000;
    }

    // Render the 1000 bytes as a 40x25 block
    Serial.print(F("\x1b[H")); 
    for (int i = 0; i < 1000; i++)
    {
      Serial.write(screen[i]);
      if ((i + 1) % 40 == 0) Serial.print(F("\r\n"));
    }

    delay(30); // Prevent serial saturation and flickering
  }
}