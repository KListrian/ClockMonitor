#include <Arduino.h>

/*
  OC1A Frequency Generator (ATmega32U4)
  Clock: Pin 9 | Reset: Pin 8
  Commands: F[Hz], G(o), S(top), P(ulse), B[count], R[cycles], H(elp)
*/

const int OC1A_PIN = 9;   // Clock Output
const int RESET_PIN = 8;  // Safe Reset Pin

unsigned long frequency = 1000;
uint8_t currentPrescalerBits = (1 << CS10);
volatile int toggleCount = 0;
unsigned long lastLedToggleMillis = 0; // For LED blinking
const unsigned long LED_BLINK_INTERVAL_MS = 300;
volatile bool isResetActive = false;
volatile bool running = false;  // Tracks if continuous mode is active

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

  for (uint8_t i = 0; i < 5; i++)
  {
    compare = (F_CPU / (2UL * prescalers[i] * freq)) - 1;
    if (compare >= 0 && compare <= 65535)
    {
      currentPrescalerBits = bits[i];
      break;
    }
  }
  if (currentPrescalerBits != 0)
  {
    OCR1A = (uint16_t)compare;
  }
  sei();
}

void stopTimer()
{
  TCCR1B &= ~((1 << CS12) | (1 << CS11) | (1 << CS10));
  TIMSK1 &= ~(1 << OCIE1A);
  digitalWrite(LED_BUILTIN, LOW); // Turn off LED when stopping
}

void startTimer(int pulses = 0)
{
  stopTimer();
  TCNT1 = 0;
  if (pulses > 0)
  {
    toggleCount = pulses * 2;
    TIMSK1 |= (1 << OCIE1A);
  }
  TCCR1B |= currentPrescalerBits;
}

void resetPinForCycles(int cycles)
{
  isResetActive = true;
  toggleCount = cycles * 2;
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
    }
  }
}

void printHelp()
{
  Serial.println("\n--- Clock32u4 v 1.1 ---");
  Serial.println("nnnn or Fnnnn : Set Freq | G : Start | S : Stop");
  Serial.println("Enter : Single Pulse | Bn : Burst");
  Serial.println("Rn    : Pull RESET (Pin 8) LOW for n cycles");
  Serial.println("H     : Help");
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
  printHelp();
}

void loop()
{
  static char buffer[16];
  static uint8_t idx = 0;

  while (Serial.available())
  {
    char c = Serial.read();
    if (c == '\n' || c == '\r')
    {
      buffer[idx] = '\0';
      if (idx == 0 || buffer[0] == 'P' || buffer[0] == 'p')
      {
        Serial.print("Pulse at ");
        Serial.println(frequency);
        running = false; // Single pulse is not continuous run
        startTimer(1);
      }
      else if (buffer[0] == 'R' || buffer[0] == 'r')
      {
        int cycles = atoi(buffer + 1);
        if (cycles > 0)
        {
          Serial.print("Reset LOW for ");
          Serial.print(cycles);
          Serial.println(" cycles");
          resetPinForCycles(cycles);
        }
      }
      else if (buffer[0] == 'B' || buffer[0] == 'b')
      {
        int count = atoi(buffer + 1);
        if (count > 0)
        {
          Serial.print("Burst (");
          Serial.print(count);
          Serial.print(") at ");
          Serial.println(frequency);
          running = false; // Burst is not continuous run
          startTimer(count);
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

          // --- KEEP RUNNING IF IT WAS ALREADY GOING ---
          if (running)
          {
            startTimer(0);
            Serial.print("Freq Updated (Running): ");
          }
          else
          {
            Serial.print("Freq Set (Stopped): ");
          }
          Serial.print(frequency);
          Serial.println(" Hz");
        }
      }
      else if (buffer[0] == 'S' || buffer[0] == 's')
      {
        stopTimer();
        running = false;
        Serial.println("Stopped");
      }
      else if (buffer[0] == 'G' || buffer[0] == 'g')
      {
        running = true;
        startTimer(0);
        Serial.print("Running at ");
        Serial.println(frequency);
      }
      else if (buffer[0] == 'H' || buffer[0] == 'h')
      {
        printHelp();
      }
      idx = 0;
    }
    else if (idx < sizeof(buffer) - 1)
    {
      buffer[idx++] = c;
    }
  }

  // LED blinking logic
  if (running)
  {
    unsigned long currentMillis = millis();
    if (currentMillis - lastLedToggleMillis >= LED_BLINK_INTERVAL_MS)
    {
      lastLedToggleMillis = currentMillis;
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN)); // Toggle LED state
    }
  }
  else if (digitalRead(LED_BUILTIN) == HIGH) // Ensure LED is off when not running
  {
    digitalWrite(LED_BUILTIN, LOW);
  }
}
