#include "dsp_speaker.h"

#ifdef USE_ESP32

#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include <esp_timer.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace esphome::dsp {

static const char *const TAG = "dsp_speaker";
static const size_t SCRATCH_SIZE = 4096;  // bytes processed per play() call

Biquad Biquad::low_shelf(float fs, float f0, float db) {
  // RBJ audio EQ cookbook, shelf slope S = 1
  const float a = powf(10.0f, db / 40.0f), w0 = 2.0f * M_PI * f0 / fs;
  const float c = cosf(w0), alpha = sinf(w0) / 2.0f * sqrtf(2.0f), k = 2.0f * sqrtf(a) * alpha;
  const float a0 = (a + 1) + (a - 1) * c + k;
  Biquad q;
  q.b0 = a * ((a + 1) - (a - 1) * c + k) / a0;
  q.b1 = 2 * a * ((a - 1) - (a + 1) * c) / a0;
  q.b2 = a * ((a + 1) - (a - 1) * c - k) / a0;
  q.a1 = -2 * ((a - 1) + (a + 1) * c) / a0;
  q.a2 = ((a + 1) + (a - 1) * c - k) / a0;
  return q;
}

Biquad Biquad::high_shelf(float fs, float f0, float db) {
  const float a = powf(10.0f, db / 40.0f), w0 = 2.0f * M_PI * f0 / fs;
  const float c = cosf(w0), alpha = sinf(w0) / 2.0f * sqrtf(2.0f), k = 2.0f * sqrtf(a) * alpha;
  const float a0 = (a + 1) - (a - 1) * c + k;
  Biquad q;
  q.b0 = a * ((a + 1) + (a - 1) * c + k) / a0;
  q.b1 = -2 * a * ((a - 1) + (a + 1) * c) / a0;
  q.b2 = a * ((a + 1) + (a - 1) * c - k) / a0;
  q.a1 = 2 * ((a - 1) - (a + 1) * c) / a0;
  q.a2 = ((a + 1) - (a - 1) * c - k) / a0;
  return q;
}

void DspSpeaker::setup() {
  this->scratch_ = std::unique_ptr<uint8_t[]>(new uint8_t[SCRATCH_SIZE]);
  this->output_speaker_->add_audio_output_callback(
      [this](uint32_t frames, int64_t timestamp) { this->audio_output_callback_(frames, timestamp); });
}

void DspSpeaker::dump_config() {
  ESP_LOGCONFIG(TAG,
                "DSP Speaker:\n"
                "  Enabled: %s, Mono: %s\n"
                "  Gain L/R: %.1f / %.1f dB\n"
                "  Treble L/R: %.1f / %.1f dB @ %.0f Hz\n"
                "  Bass: %.1f dB @ %.0f Hz",
                YESNO(this->params_.enabled), YESNO(this->params_.mono), this->params_.gain_db[0],
                this->params_.gain_db[1], this->params_.treble_db[0], this->params_.treble_db[1],
                this->params_.treble_hz, this->params_.bass_db, this->params_.bass_hz);
}

void DspSpeaker::loop() {
  // Mirror the output speaker's state so the pipeline above sees an accurate state
  switch (this->state_) {
    case speaker::STATE_STARTING:
      if (this->output_speaker_->is_running())
        this->state_ = speaker::STATE_RUNNING;
      break;
    case speaker::STATE_RUNNING:
    case speaker::STATE_STOPPING:
      if (this->output_speaker_->is_stopped()) {
        this->state_ = speaker::STATE_STOPPED;
        this->pending_len_ = 0;
      }
      break;
    case speaker::STATE_STOPPED:
      break;
  }
}

void DspSpeaker::start() {
  if (this->state_ == speaker::STATE_RUNNING || this->state_ == speaker::STATE_STARTING)
    return;
  for (int ch = 0; ch < 2; ch++) {
    this->bass_[ch].reset();
    this->treble_[ch].reset();
  }
  this->pending_off_ = this->pending_len_ = 0;
  this->dirty_ = true;
  this->output_speaker_->set_audio_stream_info(this->audio_stream_info_);
  this->output_speaker_->start();
  this->state_ = speaker::STATE_STARTING;
}

void DspSpeaker::stop() {
  this->output_speaker_->stop();
  if (this->state_ != speaker::STATE_STOPPED)
    this->state_ = speaker::STATE_STOPPING;
}

void DspSpeaker::finish() {
  this->output_speaker_->finish();
  if (this->state_ != speaker::STATE_STOPPED)
    this->state_ = speaker::STATE_STOPPING;
}

void DspSpeaker::apply_params_(uint32_t sample_rate) {
  const DspParams p = this->params_;
  const float fs = static_cast<float>(sample_rate);
  this->active_enabled_ = p.enabled;
  this->active_mono_ = p.mono;
  // Headroom: pull the level down by the largest boost so shelves can't push samples into clipping
  const float boost = std::max({0.0f, p.bass_db, p.treble_db[0], p.treble_db[1]});
  for (int ch = 0; ch < 2; ch++) {
    this->gain_[ch] = powf(10.0f, (p.gain_db[ch] - boost) / 20.0f);
    this->bass_[ch].copy_coeffs(Biquad::low_shelf(fs, p.bass_hz, p.bass_db));
    this->treble_[ch].copy_coeffs(Biquad::high_shelf(fs, std::min(p.treble_hz, fs * 0.45f), p.treble_db[ch]));
  }
}

template<typename T> void DspSpeaker::process_(T *samples, size_t frames, float full_scale) {
  const float inv = 1.0f / full_scale;
  float peak = 0.0f, sum_sq = 0.0f;
  for (size_t i = 0; i < frames; i++) {
    float l = samples[2 * i] * inv, r = samples[2 * i + 1] * inv;
    if (this->active_enabled_) {
      if (this->active_mono_)
        l = r = 0.5f * (l + r);
      float in[2] = {l, r};
      for (int ch = 0; ch < 2; ch++) {
        float y = this->treble_[ch].process(this->bass_[ch].process(in[ch])) * this->gain_[ch];
        y = std::max(-1.0f, std::min(y, 0.99999994f));  // 1.0f * 2^31 would overflow int32 after rounding
        samples[2 * i + ch] = static_cast<T>(y * full_scale);
        in[ch] = y;
      }
      l = in[0];
      r = in[1];
    }
    const float m = std::max(fabsf(l), fabsf(r));
    peak = std::max(peak, m);
    sum_sq += m * m;
  }
  // record the block's level for the LED visualisation
  const uint32_t head = this->level_head_.load(std::memory_order_relaxed);
  LevelSample &slot = this->levels_[head % LEVEL_HISTORY];
  slot.time_us = esp_timer_get_time();
  slot.peak = peak;
  slot.rms = frames ? sqrtf(sum_sq / frames) : 0.0f;
  this->level_head_.store(head + 1, std::memory_order_release);
}

float DspSpeaker::get_level_db(uint32_t delay_ms, bool peak) const {
  if (this->state_ != speaker::STATE_RUNNING)
    return -120.0f;
  const int64_t target = esp_timer_get_time() - static_cast<int64_t>(delay_ms) * 1000;
  const uint32_t head = this->level_head_.load(std::memory_order_acquire);
  const uint32_t count = std::min(head, LEVEL_HISTORY);
  for (uint32_t k = 1; k <= count; k++) {
    const LevelSample &s = this->levels_[(head - k) % LEVEL_HISTORY];
    if (s.time_us <= target) {
      if (target - s.time_us > 250000)  // nothing recent: the stream paused
        return -120.0f;
      const float v = peak ? s.peak : s.rms;
      return v > 1e-6f ? 20.0f * log10f(v) : -120.0f;
    }
  }
  return -120.0f;
}

size_t DspSpeaker::play(const uint8_t *data, size_t length, TickType_t ticks_to_wait) {
  if (this->state_ == speaker::STATE_STOPPED || !this->output_speaker_->is_running()) {
    vTaskDelay(ticks_to_wait);
    return 0;
  }

  // Finish handing over audio that was already processed before accepting new input
  if (this->pending_len_ > 0) {
    size_t written =
        this->output_speaker_->play(this->scratch_.get() + this->pending_off_, this->pending_len_, ticks_to_wait);
    this->pending_off_ += written;
    this->pending_len_ -= written;
    if (this->pending_len_ > 0)
      return 0;
  }

  const audio::AudioStreamInfo &info = this->audio_stream_info_;
  const size_t frame_bytes = info.frames_to_bytes(1);
  size_t n = std::min(length, SCRATCH_SIZE);
  n -= n % frame_bytes;
  if (n == 0)
    return 0;

  std::memcpy(this->scratch_.get(), data, n);

  if (this->dirty_.exchange(false))
    this->apply_params_(info.get_sample_rate());

  if (info.get_channels() == 2) {  // process_() also meters the level when the DSP is bypassed
    const size_t frames = n / frame_bytes;
    if (info.get_bits_per_sample() == 32) {
      this->process_(reinterpret_cast<int32_t *>(this->scratch_.get()), frames, 2147483648.0f);
    } else if (info.get_bits_per_sample() == 16) {
      this->process_(reinterpret_cast<int16_t *>(this->scratch_.get()), frames, 32768.0f);
    }
  }

  size_t written = this->output_speaker_->play(this->scratch_.get(), n, ticks_to_wait);
  if (written < n) {
    this->pending_off_ = written;
    this->pending_len_ = n - written;
  }
  return n;
}

}  // namespace esphome::dsp

#endif
