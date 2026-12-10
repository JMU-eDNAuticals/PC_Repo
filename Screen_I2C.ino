#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);   // change to 0x3F if your scanner says so

// ---------- Pins ----------
const uint8_t FLOW_PIN   = 2;   // INT0, flow sensor signal
const uint8_t BUTTON_PIN = 3;   // button between D3 and GND (uses internal pull-up)

// ---------- Settings ----------
const float PULSES_PER_LITER = 5880.0;  // calibrate yours!
const float TARGET_LITERS    = 1.0;     // "full" for the fill progress bar
const float MAX_FLOW_MLPS     = 500;    // "full" for the flow-rate bar (YF-S401 is about 1-30 L/min)

// ---------- Flow state ----------
volatile unsigned long pulseCount = 0;
float totalLiters = 0.0;
float flowmLps = 0.0;
unsigned long lastUpdate = 0;

// ---------- Screen state ----------
enum Screen { SCREEN_READOUT, SCREEN_FILL, SCREEN_FLOW, SCREEN_COUNT };
uint8_t currentScreen = SCREEN_READOUT;

// ---------- Button debounce ----------
bool lastReading = HIGH;
bool buttonState = HIGH;
unsigned long lastDebounce = 0;
const unsigned long DEBOUNCE_MS = 50;

void onPulse() {
  pulseCount++;
}

// Custom characters 0-4: bars filled 1 to 5 pixel columns wide
void createBarChars() {
  for (uint8_t level = 0; level < 5; level++) {
    uint8_t pattern[8];
    uint8_t row = (0b11111 << (4 - level)) & 0b11111;
    for (uint8_t i = 0; i < 8; i++) pattern[i] = row;
    lcd.createChar(level, pattern);
  }
}

// Print text padded to 16 characters so old text is overwritten
void printLine(uint8_t row, const char *text) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", text);
  lcd.setCursor(0, row);
  lcd.print(buf);
}

// Draw a 16-character progress bar (80 steps) on the given row
void drawBar(uint8_t row, float fraction) {
  fraction = constrain(fraction, 0.0, 1.0);
  int totalPixels = (int)(fraction * 16 * 5 + 0.5);
  lcd.setCursor(0, row);
  for (uint8_t i = 0; i < 16; i++) {
    int cellPixels = totalPixels - i * 5;
    if (cellPixels >= 5)      lcd.write((uint8_t)4);           // full block
    else if (cellPixels <= 0) lcd.print(' ');                  // empty
    else                      lcd.write((uint8_t)(cellPixels - 1)); // partial
  }
}

void drawScreen() {
  char line[20], num1[10], num2[10];

  switch (currentScreen) {
    case SCREEN_READOUT:
      dtostrf(flowmLps, 5, 2, num1);
      snprintf(line, sizeof(line), "Flow %s mL/s", num1);
      printLine(0, line);
      dtostrf(totalLiters, 8, 3, num2);
      snprintf(line, sizeof(line), "Tot %s L", num2);
      printLine(1, line);
      break;

    case SCREEN_FILL: {
      float frac = totalLiters / TARGET_LITERS;
      int pct = (int)(constrain(frac, 0.0, 1.0) * 100.0 + 0.5);
      dtostrf(totalLiters, 4, 2, num1);
      dtostrf(TARGET_LITERS, 3, 1, num2);
      snprintf(line, sizeof(line), "%s/%sL %3d%%", num1, num2, pct);
      printLine(0, line);
      drawBar(1, frac);
      break;
    }

    case SCREEN_FLOW:
      dtostrf(flowmLps, 5, 2, num1);
      snprintf(line, sizeof(line), "Flow %s mL/s", num1);
      printLine(0, line);
      drawBar(1, flowmLps / MAX_FLOW_MLPS);
      break;
  }
}

void checkButton() {
  bool reading = digitalRead(BUTTON_PIN);

  if (reading != lastReading) {
    lastDebounce = millis();          // pin changed, restart the timer
  }
  if ((millis() - lastDebounce) > DEBOUNCE_MS && reading != buttonState) {
    buttonState = reading;
    if (buttonState == LOW) {         // pressed (pulled to GND)
      currentScreen = (currentScreen + 1) % SCREEN_COUNT;
      lcd.clear();
      drawScreen();                   // update right away, don't wait for the next second
    }
  }
  lastReading = reading;
}

void setup() {
  Serial.begin(9600);

  pinMode(FLOW_PIN, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), onPulse, FALLING);

  lcd.init();
  lcd.backlight();
  createBarChars();
  lcd.clear();
  drawScreen();

  lastUpdate = millis();
}

void loop() {
  checkButton();   // runs every pass so presses feel instant

  unsigned long now = millis();
  unsigned long elapsed = now - lastUpdate;

  if (elapsed >= 1000) {
    noInterrupts();
    unsigned long pulses = pulseCount;
    pulseCount = 0;
    interrupts();
    lastUpdate = now;

    float seconds = elapsed / 1000.0;
    float liters = pulses / PULSES_PER_LITER;
    flowmLps = (liters / seconds) * 1000;
    totalLiters += liters;

    Serial.print(flowmLps, 2);
    Serial.print(" mL/s  total ");
    Serial.println(totalLiters, 3);

    drawScreen();
  }
}
