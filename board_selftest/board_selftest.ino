// ESP32-S3-Zero self-test: run with NOTHING connected to the pins.
// Finds pins shorted to GND/3V3 and solder bridges between pins.
#include <Arduino.h>

// Exposed pins on the S3-Zero (GP0 = BOOT button, GP21 = RGB LED, not tested)
const int PINS[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 38, 39, 40, 41, 42, 45};
const int N = sizeof(PINS) / sizeof(PINS[0]);

int readWith(int pin, int mode) {
  pinMode(pin, mode);
  delayMicroseconds(300);
  return digitalRead(pin);
}

void runTest() {
  int problems = 0;
  Serial.println("\n=========== ESP32-S3-Zero self-test ===========");
  Serial.printf("Chip: %s rev %d, %d cores, %lu MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz());
  Serial.printf("Flash: %lu KB   PSRAM: %lu KB   free heap: %lu KB\n",
                (unsigned long)(ESP.getFlashChipSize() / 1024), (unsigned long)(ESP.getPsramSize() / 1024),
                (unsigned long)(ESP.getFreeHeap() / 1024));
  Serial.printf("Internal temp: %.1f C\n", temperatureRead());

  Serial.println("\n-- 1. Each pin vs GND / 3V3 --");
  for (int k = 0; k < N; k++) {
    int p = PINS[k];
    int up = readWith(p, INPUT_PULLUP);
    int down = readWith(p, INPUT_PULLDOWN);
    pinMode(p, INPUT);
    if (up && !down) continue;  // free pin: follows its pull resistor
    problems++;
    if (!up && !down) Serial.printf("  GP%-2d  STUCK LOW  -> shorted to GND (or something connected)\n", p);
    else if (up && down) Serial.printf("  GP%-2d  STUCK HIGH -> shorted to 3V3/5V (or something connected)\n", p);
    else Serial.printf("  GP%-2d  inverted reading - odd, check this pin\n", p);
  }

  Serial.println("\n-- 2. Bridges between pins --");
  for (int a = 0; a < N; a++) {
    int pa = PINS[a];
    for (int b = 0; b < N; b++) if (b != a) pinMode(PINS[b], INPUT_PULLDOWN);
    pinMode(pa, OUTPUT); digitalWrite(pa, HIGH); delayMicroseconds(300);
    for (int b = a + 1; b < N; b++) {
      int pb = PINS[b];
      bool hi = digitalRead(pb);
      for (int c = 0; c < N; c++) if (c != a) pinMode(PINS[c], INPUT_PULLUP);
      digitalWrite(pa, LOW); delayMicroseconds(300);
      bool lo = !digitalRead(pb);
      for (int c = 0; c < N; c++) if (c != a) pinMode(PINS[c], INPUT_PULLDOWN);
      digitalWrite(pa, HIGH); delayMicroseconds(300);
      if (hi && lo) { Serial.printf("  GP%d <-> GP%d  BRIDGED (solder bridge?)\n", pa, pb); problems++; }
    }
    pinMode(pa, INPUT);
  }
  for (int k = 0; k < N; k++) pinMode(PINS[k], INPUT);

  Serial.println("\n-- Result --");
  if (problems == 0) Serial.println("  ALL PINS OK: no shorts, no bridges. The board looks healthy.");
  else Serial.printf("  %d problem(s) found - see above.\n", problems);
  Serial.println("  RGB LED should be cycling red/green/blue.");
}

void setup() {
  Serial.begin(115200);
  delay(2000);
}

void loop() {
  runTest();
  for (int i = 0; i < 6; i++) {
    rgbLedWrite(21, 20, 0, 0); delay(300);
    rgbLedWrite(21, 0, 20, 0); delay(300);
    rgbLedWrite(21, 0, 0, 20); delay(300);
  }
  rgbLedWrite(21, 0, 0, 0);
}
