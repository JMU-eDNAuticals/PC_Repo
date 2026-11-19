#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// 16x2 LCD with I2C backpack. SDA -> A4, SCL -> A5 on the Uno.
// Change 0x27 to 0x3F (or whatever the I2C scanner reports) if needed.
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Flow sensor
const uint8_t FLOW_PIN = 2;               // INT0 on the Uno
const float PULSES_PER_LITER = 5880.0;    // YF-S401: F = 98 * Q(L/min) -> 98*60 pulses/L. Calibrate yours!

volatile unsigned long pulseCount = 0;
float totalLiters = 0.0;
unsigned long lastUpdate = 0;

void onPulse() {
  pulseCount++;
}

void setup() {
  Serial.begin(9600);

  pinMode(FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), onPulse, FALLING);

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Flow meter");
  lcd.setCursor(0, 1);
  lcd.print("Starting...");

  lastUpdate = millis();
}

void loop() {
  unsigned long now = millis();
  unsigned long elapsed = now - lastUpdate;

  if (elapsed >= 1000) {
    // Safely grab and reset the pulse count
    noInterrupts();
    unsigned long pulses = pulseCount;
    pulseCount = 0;
    interrupts();
    lastUpdate = now;

    float seconds = elapsed / 1000.0;
    float liters = pulses / PULSES_PER_LITER;
    float flowLpm = (liters / seconds) * 60.0;
    totalLiters += liters;

    Serial.print(flowLpm, 2);
    Serial.print(" L/min  total ");
    Serial.println(totalLiters, 3);

    // Build each line as a fixed 16-character string so old digits
    // get overwritten without needing lcd.clear() (which causes flicker).
    // dtostrf is used because AVR snprintf doesn't support %f.
    char flowStr[10], totStr[12];
    char line0[20], line1[20];

    dtostrf(flowLpm, 5, 2, flowStr);       // e.g. "12.34"
    dtostrf(totalLiters, 8, 3, totStr);    // e.g. " 123.456"

    snprintf(line0, sizeof(line0), "%-16s", (String("Flow ") + flowStr + " L/m").c_str());
    snprintf(line1, sizeof(line1), "%-16s", (String("Tot ") + totStr + " L").c_str());

    lcd.setCursor(0, 0);
    lcd.print(line0);
    lcd.setCursor(0, 1);
    lcd.print(line1);
  }
}
