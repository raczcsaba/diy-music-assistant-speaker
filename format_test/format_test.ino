// Cycles sample rates x bit depths and reports whether the DigiAMP+ (TAS5756M) locks and plays.
#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>

#define PIN_BCLK 4
#define PIN_LRCK 5
#define PIN_DOUT 6
#define PIN_SDA  7
#define PIN_SCL  8
#define PIN_MUTE 9
#define AMP      0x4C

I2SClass i2s;

void wr(uint8_t r, uint8_t v) { Wire.beginTransmission(AMP); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
int rd(uint8_t r) {
  Wire.beginTransmission(AMP); Wire.write(r);
  if (Wire.endTransmission(false)) return -1;
  if (Wire.requestFrom((uint8_t)AMP, (uint8_t)1) != 1) return -1;
  return Wire.read();
}

struct Fmt { uint32_t rate; int bits; };   // bits: 16 = 16-bit slots, 24 = 24-bit audio in 32-bit slots, 32 = 32-bit
const Fmt FMTS[] = {
  {44100,16},{44100,24},{44100,32},
  {48000,16},{48000,24},{48000,32},
  {88200,16},{88200,24},{88200,32},
  {96000,16},{96000,24},{96000,32},
  {176400,16},{176400,24},{176400,32},
  {192000,16},{192000,24},{192000,32},
  {384000,32},
};

void playTone(uint32_t rate, int bits, uint32_t ms) {
  static float ph = 0;
  const float step = 2 * PI * 440.0f / rate;
  uint32_t frames = (uint64_t)rate * ms / 1000;
  if (bits == 16) {
    int16_t buf[512];
    while (frames) {
      uint32_t n = min<uint32_t>(frames, 256);
      for (uint32_t i = 0; i < n; i++) { int16_t s = sinf(ph) * 0.25f * 32767; ph += step; if (ph > 2*PI) ph -= 2*PI; buf[2*i] = s; buf[2*i+1] = 0; }
      i2s.write((uint8_t*)buf, n * 4); frames -= n;
    }
  } else {
    int32_t buf[512];
    while (frames) {
      uint32_t n = min<uint32_t>(frames, 256);
      for (uint32_t i = 0; i < n; i++) {
        int32_t s = (int32_t)(sinf(ph) * 0.25f * 2147483647.0f); ph += step; if (ph > 2*PI) ph -= 2*PI;
        if (bits == 24) s &= 0xFFFFFF00;     // 24-bit audio in a 32-bit slot
        buf[2*i] = s; buf[2*i+1] = 0;
      }
      i2s.write((uint8_t*)buf, n * 8); frames -= n;
    }
  }
}

const char *fsName(int v) {
  switch ((v >> 4) & 7) { case 0: return "error"; case 1: return "8k"; case 2: return "16k"; case 3: return "32-48k";
    case 4: return "88.2-96k"; case 5: return "176.4-192k"; case 6: return "384k"; default: return "?"; }
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  pinMode(PIN_MUTE, OUTPUT); digitalWrite(PIN_MUTE, LOW);
  Wire.begin(PIN_SDA, PIN_SCL, 100000);
  Serial.println("\n=== DigiAMP+ format test (440 Hz on LEFT, 2 s each) ===");
  Serial.println("rate     bits  BCLK      state           detFS       clkdet clkerr  result");
}

void loop() {
  for (const Fmt &f : FMTS) {
    digitalWrite(PIN_MUTE, LOW);
    i2s.end();
    i2s.setPins(PIN_BCLK, PIN_LRCK, PIN_DOUT);
    bool ok = i2s.begin(I2S_MODE_STD, f.rate, f.bits == 16 ? I2S_DATA_BIT_WIDTH_16BIT : I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO);
    uint32_t bclk = f.rate * (f.bits == 16 ? 32 : 64);
    if (!ok) { Serial.printf("%-8lu %-5d %-9lu ESP I2S init FAILED\n", (unsigned long)f.rate, f.bits, (unsigned long)bclk); continue; }
    // configure amp for this format
    wr(0x00, 0x00); wr(0x02, 0x10); wr(0x01, 0x11); delay(5); wr(0x01, 0x00); wr(0x02, 0x10);
    wr(0x0D, 0x10);                                   // PLL ref = BCLK
    wr(0x25, 0x08);                                   // ignore clock halt
    wr(0x28, f.bits == 16 ? 0x00 : f.bits == 24 ? 0x02 : 0x03);  // word length
    wr(0x3D, 0x50); wr(0x3E, 0x50); wr(0x03, 0x00);
    wr(0x02, 0x00);
    playTone(f.rate, f.bits, 400);                    // let the PLL lock
    digitalWrite(PIN_MUTE, HIGH);
    playTone(f.rate, f.bits, 1200);
    int st = rd(0x76), fs = rd(0x5B), cd = rd(0x5E), ce = rd(0x5F);
    bool run = st >= 0 && (st & 0x0F) == 5;
    Serial.printf("%-8lu %-5d %-9lu 0x%02X %-10s %-11s 0x%02X   0x%02X    %s\n", (unsigned long)f.rate, f.bits, (unsigned long)bclk,
                  st & 0xFF, run ? "RUN" : "not running", fsName(fs), cd & 0xFF, ce & 0xFF, run ? "OK" : "FAIL");
    playTone(f.rate, f.bits, 400);
    digitalWrite(PIN_MUTE, LOW);
  }
  Serial.println("=== done, repeating in 10 s ===");
  delay(10000);
}
