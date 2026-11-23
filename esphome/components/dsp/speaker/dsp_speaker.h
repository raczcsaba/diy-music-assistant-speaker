#pragma once

#ifdef USE_ESP32

#include "esphome/components/speaker/speaker.h"
#include "esphome/core/component.h"

#include <atomic>
#include <memory>

namespace esphome::dsp {

/// Transposed direct form II biquad
struct Biquad {
  float b0{1.0f}, b1{0.0f}, b2{0.0f}, a1{0.0f}, a2{0.0f};
  float z1{0.0f}, z2{0.0f};

  inline float process(float x) {
    float y = this->b0 * x + this->z1;
    this->z1 = this->b1 * x - this->a1 * y + this->z2;
    this->z2 = this->b2 * x - this->a2 * y;
    return y;
  }
  void reset() { this->z1 = this->z2 = 0.0f; }
  void copy_coeffs(const Biquad &o) {
    this->b0 = o.b0;
    this->b1 = o.b1;
    this->b2 = o.b2;
    this->a1 = o.a1;
    this->a2 = o.a2;
  }
  static Biquad low_shelf(float fs, float f0, float db);
  static Biquad high_shelf(float fs, float f0, float db);
};

struct DspParams {
  bool enabled{true};
  bool mono{true};
  float gain_db[2]{-6.0f, 0.0f};    // left, right
  float treble_db[2]{-6.0f, -3.0f};  // high shelf per channel
  float treble_hz{3000.0f};
  float bass_db{2.0f};  // low shelf, both channels
  float bass_hz{150.0f};
};

class DspSpeaker final : public Component, public speaker::Speaker {
 public:
  float get_setup_priority() const override { return esphome::setup_priority::DATA; }
  void setup() override;
  void loop() override;
  void dump_config() override;

  size_t play(const uint8_t *data, size_t length, TickType_t ticks_to_wait) override;
  size_t play(const uint8_t *data, size_t length) override { return this->play(data, length, 0); }

  void start() override;
  void stop() override;
  void finish() override;

  void set_pause_state(bool pause_state) override { this->output_speaker_->set_pause_state(pause_state); }
  bool get_pause_state() const override { return this->output_speaker_->get_pause_state(); }
  bool has_buffered_data() const override { return this->pending_len_ > 0 || this->output_speaker_->has_buffered_data(); }

  void set_mute_state(bool mute_state) override {
    this->mute_state_ = mute_state;
    this->output_speaker_->set_mute_state(mute_state);
  }
  bool get_mute_state() override { return this->output_speaker_->get_mute_state(); }
  void set_volume(float volume) override {
    this->volume_ = volume;
    this->output_speaker_->set_volume(volume);
  }
  float get_volume() override { return this->output_speaker_->get_volume(); }

  void set_output_speaker(speaker::Speaker *speaker) { this->output_speaker_ = speaker; }

  // Runtime controls (safe to call from the main loop while audio is playing)
  void set_enabled(bool v) { this->params_.enabled = v; this->dirty_ = true; }
  void set_mono(bool v) { this->params_.mono = v; this->dirty_ = true; }
  void set_gain_db(int ch, float db) { this->params_.gain_db[ch & 1] = db; this->dirty_ = true; }
  void set_treble_db(int ch, float db) { this->params_.treble_db[ch & 1] = db; this->dirty_ = true; }
  void set_treble_hz(float hz) { this->params_.treble_hz = hz; this->dirty_ = true; }
  void set_bass_db(float db) { this->params_.bass_db = db; this->dirty_ = true; }
  void set_bass_hz(float hz) { this->params_.bass_hz = hz; this->dirty_ = true; }

  /// Level of the audio that is leaving the speaker now, in dBFS (-120 when silent or stopped).
  /// delay_ms compensates for audio still queued in the output buffer.
  float get_level_db(uint32_t delay_ms, bool peak = false) const;

 protected:
  void apply_params_(uint32_t sample_rate);
  template<typename T> void process_(T *samples, size_t frames, float full_scale);

  speaker::Speaker *output_speaker_{nullptr};

  DspParams params_;
  std::atomic<bool> dirty_{true};

  // Active state, only touched by the audio task
  bool active_enabled_{true};
  bool active_mono_{true};
  float gain_[2]{1.0f, 1.0f};
  Biquad bass_[2], treble_[2];

  struct LevelSample {
    int64_t time_us;
    float peak;
    float rms;
  };
  static const uint32_t LEVEL_HISTORY = 64;  // ~0.7 s of 10 ms blocks
  LevelSample levels_[LEVEL_HISTORY]{};
  std::atomic<uint32_t> level_head_{0};

  std::unique_ptr<uint8_t[]> scratch_;
  size_t pending_off_{0};
  size_t pending_len_{0};
};

}  // namespace esphome::dsp

#endif
