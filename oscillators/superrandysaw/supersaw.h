// superrandysaw — 7-voice PolyBLEP supersaw with sub-octave.
// Part of Randylogue. MIT License, see LICENSE.
//
// Pure DSP: no logue SDK includes, so it compiles both for the minilogue xd
// (via unit.cpp) and natively for the desktop WAV harness.
#pragma once

#include <stdint.h>

namespace randylogue {

class SuperSaw {
 public:
  static const int kNumSaws = 7;
  static const int kCenter = 3;

  enum PhaseMode { kPhaseFree = 0, kPhaseReset = 1 };

  void init(uint32_t seed) {
    rng_ = seed ? seed : 0x9E3779B9u;
    for (int i = 0; i < kNumSaws; ++i) phase_[i] = rand01();
    sub_phase_ = 0.f;
    spread_ = 0.5f;
    spread_smooth_ = 0.5f;
    mix_ = 0.5f;
    curve_ = 0.5f;
    sub_level_ = 0.f;
    phase_mode_ = kPhaseFree;
    update_gains();
  }

  // ---- parameters (all 0..1 unless noted) ---------------------------------
  void set_spread(float v) { spread_ = clamp01(v); }
  void set_mix(float v) { mix_ = clamp01(v); update_gains(); }
  // 0 = linear detune response, 1 = cubic (fine control near zero).
  void set_curve(float v) { curve_ = clamp01(v); }
  void set_sub_level(float v) { sub_level_ = clamp01(v); update_gains(); }
  void set_phase_mode(int m) { phase_mode_ = m ? kPhaseReset : kPhaseFree; }

  void note_on() {
    if (phase_mode_ == kPhaseReset) {
      // Deterministic but non-zero spread of start phases: identical attack
      // every note, without all saws summing into one big spike.
      for (int i = 0; i < kNumSaws; ++i) phase_[i] = kResetPhase[i];
      sub_phase_ = 0.f;
    }
    // Free-run: leave phases running (classic supersaw behaviour).
  }

  // w0:  fundamental frequency / samplerate (cycles per sample).
  // lfo: bipolar modulation added to spread (-1..1), e.g. the xd's shape LFO.
  // out: frames mono samples in -1..1.
  void render(float w0, float lfo, float* out, uint32_t frames) {
    // Smooth spread per block to avoid zipper noise on knob moves.
    const float target = clamp01(spread_ + lfo);
    spread_smooth_ += 0.25f * (target - spread_smooth_);
    const float s = spread_smooth_;
    const float amount = (1.f - curve_) * s + curve_ * s * s * s;

    float dt[kNumSaws];
    for (int i = 0; i < kNumSaws; ++i) {
      dt[i] = clamp_dt(w0 * (1.f + kDetune[i] * amount));
    }
    const float sub_dt = clamp_dt(0.5f * w0);

    const float gc = gain_center_;
    const float gs = gain_side_;
    const float gsub = gain_sub_;

    for (uint32_t n = 0; n < frames; ++n) {
      float side = 0.f;
      for (int i = 0; i < kNumSaws; ++i) {
        if (i == kCenter) continue;
        side += saw(phase_[i], dt[i]);
        phase_[i] = wrap(phase_[i] + dt[i]);
      }
      const float center = saw(phase_[kCenter], dt[kCenter]);
      phase_[kCenter] = wrap(phase_[kCenter] + dt[kCenter]);

      const float sub = square(sub_phase_, sub_dt);
      sub_phase_ = wrap(sub_phase_ + sub_dt);

      out[n] = clamp1(gc * center + gs * side + gsub * sub);
    }
  }

 private:
  // Relative detune per saw (Adam Szabo's analysis of the JP-8000 supersaw).
  static constexpr float kDetune[kNumSaws] = {
      -0.11002313f, -0.06288439f, -0.01952356f, 0.f,
      0.01991221f,  0.06216538f,  0.10745242f};
  static constexpr float kResetPhase[kNumSaws] = {
      0.f, 0.37f, 0.71f, 0.13f, 0.52f, 0.89f, 0.26f};

  void update_gains() {
    // Center/side curves from the same analysis, plus loudness normalisation:
    // detuned saws add roughly in power, so sides count ~sqrt(6) ≈ 2.45.
    const float m = mix_;
    const float center = -0.55366f * m + 0.99785f;
    const float side = -0.73764f * m * m + 1.2841f * m + 0.044372f;
    const float sub = 0.8f * sub_level_;
    const float norm = 0.6f / (center + 2.45f * side + sub);
    gain_center_ = center * norm;
    gain_side_ = side * norm;
    gain_sub_ = sub * norm;
  }

  static inline float poly_blep(float t, float dt) {
    if (t < dt) {
      t /= dt;
      return t + t - t * t - 1.f;
    }
    if (t > 1.f - dt) {
      t = (t - 1.f) / dt;
      return t * t + t + t + 1.f;
    }
    return 0.f;
  }

  static inline float saw(float p, float dt) {
    return 2.f * p - 1.f - poly_blep(p, dt);
  }

  static inline float square(float p, float dt) {
    float y = p < 0.5f ? 1.f : -1.f;
    y += poly_blep(p, dt);
    y -= poly_blep(wrap(p + 0.5f), dt);
    return y;
  }

  static inline float wrap(float p) { return p >= 1.f ? p - 1.f : p; }
  static inline float clamp01(float v) { return v < 0.f ? 0.f : (v > 1.f ? 1.f : v); }
  static inline float clamp1(float v) { return v < -1.f ? -1.f : (v > 1.f ? 1.f : v); }
  // PolyBLEP and the single-subtraction wrap both need dt < 0.5.
  static inline float clamp_dt(float dt) { return dt > 0.49f ? 0.49f : dt; }

  float rand01() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return (rng_ >> 8) * (1.f / 16777216.f);
  }

  float phase_[kNumSaws];
  float sub_phase_;
  float spread_, spread_smooth_, mix_, curve_, sub_level_;
  float gain_center_, gain_side_, gain_sub_;
  int phase_mode_;
  uint32_t rng_;
};

constexpr float SuperSaw::kDetune[SuperSaw::kNumSaws];
constexpr float SuperSaw::kResetPhase[SuperSaw::kNumSaws];

}  // namespace randylogue
