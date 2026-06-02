#include <Arduino.h>

/*
  OC1A Frequency Generator (ATmega32U4)
  Clock: Pin 9 | Reset: Pin 8
  ANSI terminal UI over Serial.
  Commands: F[Hz], G(o), S(top), P(ulse), B[count], R[cycles], M(onitor), H(elp)
*/

const int OC1A_PIN = 9;   // Clock Output
const int RESET_PIN = 8;  // Safe Reset Pin
const unsigned long SERIAL_MONITOR_BAUD = 115200;

unsigned long frequency = 1000;
uint8_t currentPrescalerBits = (1 << CS10);
uint16_t currentPrescalerValue = 1;
uint16_t currentCompareValue = 0;
volatile int toggleCount = 0;
unsigned long lastLedToggleMicros = 0; // For LED blinking
const unsigned long LED_MIN_CLOCK_HZ = 1;
const unsigned long LED_MAX_CLOCK_HZ = 2000000UL;
const float LED_MIN_BLINK_HZ = 1.0f;
const float LED_MAX_BLINK_HZ = 100.0f;
volatile bool isResetActive = false;
volatile bool running = false;  // Tracks if continuous mode is active
char statusMessage[64] = "Ready";
bool uiDirty = true;
bool serialMonitorMode = false;
char monitorInput[16];
uint8_t monitorInputIdx = 0;
bool monitorCommandActive = false;

enum TimedAction : uint8_t
{
  ACTION_NONE,
  ACTION_PULSE,
  ACTION_BURST,
  ACTION_RESET
};

volatile TimedAction activeTimedAction = ACTION_NONE;
volatile TimedAction completedTimedAction = ACTION_NONE;

void setupTimer(unsigned long freq)
{
  if (freq == 0) return;
  cli();
  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  TIMSK1 = 0;

  TCCR1A |= (1 << COM1A0);  // Toggle OC1A hardware pin
  TCCR1B |= (1 << WGM12);   // CTC Mode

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
  digitalWrite(LED_BUILTIN, LOW); // Turn off LED when stopping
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

void startTimer(int pulses = 0, TimedAction action = ACTION_NONE)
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

void drawUi(const char* input)
{
  char freqText[18];
  formatFrequency(freqText, sizeof(freqText), frequency);
  int pendingToggles = getToggleCountSnapshot();

  // Gå till hemposition (1,1) och rensa allt från markören och nedåt (Erase in Display).
  // Detta rensar hela UI-ytan effektivt utan det kraftiga blink som \x1b[2J (Clear Screen) ger,
  // och ser till att inga "skräptecken" blir kvar om ett meddelande blir kortare än det förra.
  Serial.print(F("\x1b[H\x1b[J"));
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
  Serial.println(F("  F1000      2.5k       1m"));
  Serial.println(F("  B10 burst  R4 reset   M serial monitor"));
  Serial.println(F("  H redraw"));
  Serial.println();

  Serial.print(F("\x1b[1;37mStatus:\x1b[0m "));
  Serial.println(statusMessage);
  Serial.println();
  Serial.print(F("\x1b[1;36m>\x1b[0m "));
  Serial.print(input);
  uiDirty = false;
}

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
  Serial.println(F("Type @32u4 and press Enter to return to the clock console."));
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

    Serial.write(c);

    if (!monitorCommandActive)
    {
      if (c == '@')
      {
        monitorCommandActive = true;
        monitorInputIdx = 0;
        monitorInput[monitorInputIdx++] = c;
        monitorInput[monitorInputIdx] = '\0';
      }
      else
      {
        Serial1.write(c);
      }
      continue;
    }

    if (c == '\n' || c == '\r')
    {
      monitorInput[monitorInputIdx] = '\0';
      if (strcmp(monitorInput, "@32u4") == 0)
      {
        returnToClockMode();
        return;
      }
      forwardMonitorInput(c);
    }
    else if (monitorInputIdx < sizeof(monitorInput) - 1)
    {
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

void processCommand(char* buffer)
{
  if (buffer[0] == '\0' || buffer[0] == 'P' || buffer[0] == 'p')
  {
    running = false; // Single pulse is not continuous run
    startTimer(1, ACTION_PULSE);
    snprintf(statusMessage, sizeof(statusMessage), "Pulse at %lu Hz", frequency);
    uiDirty = true;
  }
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
      running = false; // Burst is not continuous run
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

    // Check for suffixes k (kilo) or m (mega)
    for (uint8_t i = 0; buffer[i] != '\0'; i++)
    {
      char low = tolower(buffer[i]);
      if (low == 'k') { val *= 1000.0f; break; }
      if (low == 'm') { val *= 1000000.0f; break; }
    }

    unsigned long newFreq = (unsigned long)(val + 0.5f); // Round to nearest Hz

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
  else if (buffer[0] == 'M' || buffer[0] == 'm')
  {
    startSerialMonitorMode();
  }
  else
  {
    setStatus("Unknown command. Try G, S, F1000, B10, R4, P, M, or H");
  }
}

void setup()
{
  pinMode(OC1A_PIN, OUTPUT);
  pinMode(RESET_PIN, OUTPUT);
  pinMode(LED_BUILTIN, OUTPUT); // Initialize LED pin
  digitalWrite(RESET_PIN, HIGH);
  digitalWrite(LED_BUILTIN, LOW); // Ensure LED is off initially
  Serial.begin(115200);
  while (!Serial)
    ;
  setupTimer(frequency);
  setStatus("Ready. ANSI terminal UI enabled");
}

void loop()
{
  static char buffer[16];
  static uint8_t idx = 0;
  static char lastChar = 0;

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
      // Handle CRLF by skipping \n if it immediately follows \r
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
        Serial.print(F("\b \b")); // Echo backspace lokalt istället för full redraw
      }
    }
    else if (idx < sizeof(buffer) - 1)
    {
      buffer[idx++] = c;
      buffer[idx] = '\0';
      Serial.print(c); // Echo tecknet lokalt
    }
    lastChar = c;
  }

  // LED blinking logic
  if (running)
  {
    unsigned long currentMicros = micros();
    unsigned long ledToggleIntervalMicros = getLedToggleIntervalMicros();
    if (currentMicros - lastLedToggleMicros >= ledToggleIntervalMicros)
    {
      lastLedToggleMicros = currentMicros;
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Toggle LED state
    }
  }
  else if (digitalRead(LED_BUILTIN) == HIGH) // Ensure LED is off when not running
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
