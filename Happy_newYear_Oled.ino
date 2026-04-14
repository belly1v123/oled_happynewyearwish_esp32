#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#if defined(ARDUINO_ARCH_ESP32) && __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

// OLED setup
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Pins
#if defined(ARDUINO_ARCH_ESP32)
#define BUZZER_PIN 19
#define BUTTON_PIN 18
#define BUZZER_CHANNEL 0
int ledPins[] = {13, 12, 27, 14};

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
#define BUZZER_LEDC_TARGET BUZZER_PIN
#else
#define BUZZER_LEDC_TARGET BUZZER_CHANNEL
#endif
#else
#define BUZZER_PIN 6
#define BUTTON_PIN 7
int ledPins[] = {2, 3, 4, 5};
#endif

// Notes
#define NOTE_C4 262
#define NOTE_D4 294
#define NOTE_E4 330
#define NOTE_F4 349
#define NOTE_G4 392
#define NOTE_A4 440
#define NOTE_B4 494
#define NOTE_C5 523
#define NOTE_D5 587
#define NOTE_E5 659
#define NOTE_G5 784

int melody[] = {
    NOTE_C4, NOTE_D4, NOTE_E4, NOTE_C4, NOTE_E4, NOTE_F4, NOTE_G4,
    NOTE_G4, NOTE_A4, NOTE_G4, NOTE_F4, NOTE_E4, NOTE_C4,
    NOTE_D4, NOTE_E4, NOTE_F4, NOTE_E4, NOTE_D4, NOTE_C4, NOTE_C5,
    NOTE_G4, NOTE_E4, NOTE_C4};

int noteDurations[] = {
    4, 4, 4, 4, 4, 4, 2,
    4, 4, 4, 4, 4, 2,
    4, 4, 4, 4, 4, 2, 2,
    4, 4, 1};

// Melody logic
unsigned long noteStartTime = 0;
int noteIndex = 0;
bool notePlaying = false;

// Graphics timing
unsigned long lastSparkleFrame = 0;
unsigned long countdownTickTime = 0;
int countdownValue = 10;
bool lastButtonState = HIGH;
bool timedBuzzerActive = false;
unsigned long timedBuzzerStopAt = 0;

enum ShowMode
{
  WAIT_PRESS,
  COUNTDOWN,
  CELEBRATE
};

ShowMode showMode = WAIT_PRESS;

void stopOutputs();
void handleMelody();
void drawCelebrationFrame();
void drawCountdownFrame(int value);
void setupBuzzer();
void buzzerPlay(int freq, int durationMs);
void buzzerStop();
void updateTimedBuzzer();

void setupBuzzer()
{
#if defined(ARDUINO_ARCH_ESP32)
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcAttach(BUZZER_PIN, 2000, 8);
#else
  ledcSetup(BUZZER_CHANNEL, 2000, 8);
  ledcAttachPin(BUZZER_PIN, BUZZER_CHANNEL);
#endif
#endif
}

void buzzerPlay(int freq, int durationMs)
{
#if defined(ARDUINO_ARCH_ESP32)
  ledcWriteTone(BUZZER_LEDC_TARGET, freq);
  if (durationMs > 0)
  {
    timedBuzzerActive = true;
    timedBuzzerStopAt = millis() + (unsigned long)durationMs;
  }
#else
  tone(BUZZER_PIN, freq, durationMs);
#endif
}

void buzzerStop()
{
#if defined(ARDUINO_ARCH_ESP32)
  timedBuzzerActive = false;
  ledcWriteTone(BUZZER_LEDC_TARGET, 0);
#else
  noTone(BUZZER_PIN);
#endif
}

void updateTimedBuzzer()
{
#if defined(ARDUINO_ARCH_ESP32)
  if (timedBuzzerActive && millis() >= timedBuzzerStopAt)
  {
    buzzerStop();
  }
#endif
}

void setup()
{
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  for (int i = 0; i < 4; i++)
  {
    pinMode(ledPins[i], OUTPUT);
  }

  setupBuzzer();

#if defined(ARDUINO_ARCH_ESP32)
  Wire.begin(21, 22);
#endif

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
  {
    while (true)
    {
    }
  }

  display.setTextColor(WHITE);
  display.clearDisplay();
  display.display();

#if defined(ARDUINO_ARCH_ESP32)
  randomSeed(analogRead(34));
#else
  randomSeed(analogRead(A0));
#endif
}

void loop()
{
  updateTimedBuzzer();

  bool pressed = (digitalRead(BUTTON_PIN) == LOW);
  bool pressedEdge = (lastButtonState == HIGH && pressed);
  lastButtonState = pressed;

  if (pressedEdge)
  {
    showMode = COUNTDOWN;
    countdownValue = 10;
    countdownTickTime = millis();
    stopOutputs();
    buzzerPlay(1200, 120);
    drawCountdownFrame(countdownValue);
  }

  if (showMode == COUNTDOWN)
  {
    unsigned long now = millis();
    if (now - countdownTickTime >= 1000)
    {
      countdownTickTime = now;
      countdownValue--;

      if (countdownValue > 0)
      {
        buzzerPlay(1200, 120);
        drawCountdownFrame(countdownValue);
      }
      else
      {
        showMode = CELEBRATE;
        noteIndex = 0;
        notePlaying = false;
        lastSparkleFrame = 0;
      }
    }
    return;
  }

  if (showMode == CELEBRATE)
  {
    handleMelody();

    if (millis() - lastSparkleFrame >= 120)
    {
      lastSparkleFrame = millis();
      drawCelebrationFrame();
    }
    return;
  }

  stopOutputs();
}

void handleMelody()
{
  unsigned long now = millis();

  if (!notePlaying)
  {
    int duration = 1000 / noteDurations[noteIndex];
    buzzerPlay(melody[noteIndex], duration);
    digitalWrite(ledPins[noteIndex % 4], HIGH);
    noteStartTime = now;
    notePlaying = true;
  }

  int noteDuration = 1000 / noteDurations[noteIndex];
  if (now - noteStartTime > noteDuration * 1.3)
  {
    buzzerStop();
    digitalWrite(ledPins[noteIndex % 4], LOW);
    noteIndex++;

    if (noteIndex >= (int)(sizeof(melody) / sizeof(int)))
    {
      noteIndex = 0;
    }

    notePlaying = false;
  }
}

void drawCelebrationFrame()
{
  display.clearDisplay();

  for (int i = 0; i < 24; i++)
  {
    int x = random(SCREEN_WIDTH);
    int y = random(SCREEN_HEIGHT);
    display.drawPixel(x, y, WHITE);
  }

  for (int i = 0; i < 6; i++)
  {
    int x0 = random(SCREEN_WIDTH);
    int y0 = random(SCREEN_HEIGHT);
    display.drawLine(x0 - 2, y0, x0 + 2, y0, WHITE);
    display.drawLine(x0, y0 - 2, x0, y0 + 2, WHITE);
  }

  display.setTextSize(2);
  display.setCursor(10, 20);
  display.println("Happy New");
  display.setCursor(10, 40);
  display.println("Year 2083");

  display.display();
}

void drawCountdownFrame(int value)
{
  display.clearDisplay();

  display.setTextSize(5);
  if (value >= 10)
  {
    display.setCursor(34, 14);
  }
  else
  {
    display.setCursor(49, 14);
  }
  display.println(value);

  for (int i = 0; i < 4; i++)
  {
    digitalWrite(ledPins[i], (i == (value % 4)) ? HIGH : LOW);
  }

  display.display();
}

void stopOutputs()
{
  buzzerStop();
  notePlaying = false;
  noteIndex = 0;

  for (int i = 0; i < 4; i++)
  {
    digitalWrite(ledPins[i], LOW);
  }
}