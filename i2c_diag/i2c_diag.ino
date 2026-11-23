// I2C wiring diagnostic for the DigiAMP+ hookup
#include <Arduino.h>
#include <Wire.h>

#define PIN_SDA 7
#define PIN_SCL 8

const char *level(int pin) {
  pinMode(pin, INPUT_PULLDOWN); delay(5);
  int down = digitalRead(pin);
  pinMode(pin, INPUT_PULLUP); delay(5);
  int up = digitalRead(pin);
  pinMode(pin, INPUT);
  if (down && up) return "HIGH (pulled up by the amp board - good)";
  if (!down && !up) return "LOW (shorted to GND or held low)";
  return "FLOATING (no pull-up from amp: unpowered, no 3.3V, or wire not connected)";
}

int scan(int sda, int scl) {
  Wire.end();
  Wire.begin(sda, scl, 50000);
  int found = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { Serial.printf("    device at 0x%02X\n", a); found++; }
  }
  return found;
}

void setup() {
  Serial.begin(115200);
  delay(2000);
}

void loop() {
  Serial.println("\n=== I2C diagnostic ===");
  Serial.printf("SDA (GP%d): %s\n", PIN_SDA, level(PIN_SDA));
  Serial.printf("SCL (GP%d): %s\n", PIN_SCL, level(PIN_SCL));
  Serial.println("Scan SDA=GP7 SCL=GP8:");
  int a = scan(PIN_SDA, PIN_SCL);
  Serial.println("Scan swapped SDA=GP8 SCL=GP7:");
  int b = scan(PIN_SCL, PIN_SDA);
  if (!a && b) Serial.println("=> SDA and SCL wires are SWAPPED");
  if (!a && !b) Serial.println("=> nothing found either way");
  Wire.end();
  delay(3000);
}
