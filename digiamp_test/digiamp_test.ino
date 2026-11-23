// DigiAMP+ test for ESP32-S3-Zero (Arduino core 3.x)
// Plays a 440 Hz beep (1 s on / 1 s off) on the LEFT channel and
// prints the amp chip's status registers every beep so you can debug.

#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>

// ---- Pins (ESP32-S3-Zero) -> Pi header pin on the DigiAMP+ ----
#define PIN_BCLK  4   // -> header pin 12 (GPIO18, BCLK)
#define PIN_LRCK  5   // -> header pin 35 (GPIO19, LRCLK)
#define PIN_DOUT  6   // -> header pin 40 (GPIO21, DATA IN)
#define PIN_SDA   7   // -> header pin 3  (GPIO2, SDA)
#define PIN_SCL   8   // -> header pin 5  (GPIO3, SCL)
#define PIN_MUTE  9   // -> header pin 15 (GPIO22, amp mute: HIGH = unmuted)

#define SAMPLE_RATE 48000
#define TONE_HZ     440
#define AMPLITUDE   0.25f   // 0.0 .. 1.0 of full scale - keep low for a small speaker
#define VOLUME_REG  0x50    // digital volume: 0x30 = 0 dB, each +1 = -0.5 dB (0x50 = -16 dB)
#define PLAY_LEFT   true
#define PLAY_RIGHT  false

I2SClass i2s;
uint8_t ampAddr = 0;

bool writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(ampAddr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

int readReg(uint8_t reg) {
  Wire.beginTransmission(ampAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(ampAddr, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

void scanI2C() {
  Serial.println("I2C scan:");
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  found device at 0x%02X\n", a);
      if (a == 0x4C || a == 0x4D) ampAddr = a;   // TAS5756M / PCM512x family
    }
  }
}

void initAmp() {
  writeReg(0x00, 0x00);   // page 0
  writeReg(0x02, 0x10);   // standby
  writeReg(0x01, 0x11);   // reset modules + registers
  delay(10);
  writeReg(0x01, 0x00);
  writeReg(0x02, 0x10);   // stay in standby while configuring
  writeReg(0x0D, 0x10);   // PLL reference = BCLK (no MCLK from the ESP)
  writeReg(0x25, 0x08);   // ignore clock-halt detection (same as Linux driver)
  writeReg(0x3D, VOLUME_REG);  // left volume
  writeReg(0x3E, VOLUME_REG);  // right volume
  writeReg(0x03, 0x00);   // unmute L+R
  writeReg(0x02, 0x00);   // leave standby -> run
}

void printStatus() {
  if (!ampAddr) { Serial.println("No amp on I2C - check SDA/SCL/GND/3V3"); return; }
  int pwr = readReg(0x76), clk = readReg(0x5E), err = readReg(0x5F);
  const char *states[] = {"powerdown","wait CP","calibrate","calibrate","ramp up",
                          "RUN (playing)","output short!","ramp down","standby"};
  int s = pwr & 0x0F;
  Serial.printf("amp state=0x%02X (%s)  clkdet=0x%02X  clkerr=0x%02X  mutePin=%d\n",
                pwr, s <= 8 ? states[s] : "?", clk, err, digitalRead(PIN_MUTE));
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  Serial.println("\n=== DigiAMP+ test ===");

  pinMode(PIN_MUTE, OUTPUT);
  digitalWrite(PIN_MUTE, LOW);          // keep muted during setup (no pop)

  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  scanI2C();

  // Start I2S first so the chip has a BCLK to lock its PLL to
  i2s.setPins(PIN_BCLK, PIN_LRCK, PIN_DOUT);
  if (!i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("I2S init FAILED");
    while (true) delay(1000);
  }

  if (ampAddr) {
    Serial.printf("Using amp at 0x%02X\n", ampAddr);
    initAmp();
  } else {
    Serial.println("WARNING: amp not found on I2C, sending audio anyway");
  }

  delay(100);
  digitalWrite(PIN_MUTE, HIGH);         // unmute power stage
  Serial.println("Unmuted. You should hear a beep every second.");
}

void playTone(uint32_t ms) {
  static float phase = 0;
  const float step = 2.0f * PI * TONE_HZ / SAMPLE_RATE;
  int32_t buf[256 * 2];                 // 256 stereo frames
  uint32_t frames = SAMPLE_RATE * ms / 1000;
  while (frames) {
    uint32_t n = min<uint32_t>(frames, 256);
    for (uint32_t i = 0; i < n; i++) {
      int32_t v = (int32_t)(sinf(phase) * AMPLITUDE * 2147483647.0f);
      phase += step;
      if (phase > 2.0f * PI) phase -= 2.0f * PI;
      buf[i * 2]     = PLAY_LEFT  ? v : 0;
      buf[i * 2 + 1] = PLAY_RIGHT ? v : 0;
    }
    i2s.write((uint8_t *)buf, n * 2 * sizeof(int32_t));
    frames -= n;
  }
}

void playSilence(uint32_t ms) {
  int32_t buf[256 * 2] = {0};
  uint32_t frames = SAMPLE_RATE * ms / 1000;
  while (frames) {
    uint32_t n = min<uint32_t>(frames, 256);
    i2s.write((uint8_t *)buf, n * 2 * sizeof(int32_t));
    frames -= n;
  }
}

// Re-detect the amp if it was missing at boot or stopped answering (loose wire, power glitch)
void checkAmp() {
  if (ampAddr && readReg(0x76) >= 0) return;
  if (ampAddr) Serial.println("Amp stopped answering on I2C - rescanning");
  ampAddr = 0;
  for (uint8_t a : {0x4C, 0x4D}) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { ampAddr = a; break; }
  }
  if (ampAddr) {
    Serial.printf("Amp found at 0x%02X - configuring\n", ampAddr);
    digitalWrite(PIN_MUTE, LOW);
    initAmp();
    delay(50);
    digitalWrite(PIN_MUTE, HIGH);
  }
}

void loop() {
  checkAmp();
  playTone(1000);
  printStatus();
  playSilence(1000);   // keep clocks running during silence so the PLL stays locked
}
