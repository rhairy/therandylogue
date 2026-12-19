// Desktop harness: renders superrandysaw to WAV files and runs sanity checks.
// Part of Randylogue. MIT License, see LICENSE.
//
//   make -C harness && ./harness/render [outdir]
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "../oscillators/superrandysaw/supersaw.h"

using randylogue::SuperSaw;

static const int kRate = 48000;
static const uint32_t kBlock = 64;  // same block size the xd uses

static bool g_failed = false;

static void write_wav(const std::string& path, const std::vector<float>& x) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); g_failed = true; return; }
  const uint32_t data = (uint32_t)x.size() * 2, riff = 36 + data, fmt = 16, rate = kRate,
                 brate = kRate * 2;
  const uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  fwrite(&fmt, 4, 1, f); fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&rate, 4, 1, f); fwrite(&brate, 4, 1, f); fwrite(&align, 2, 1, f);
  fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f);
  for (float v : x) {
    float c = v > 1.f ? 1.f : (v < -1.f ? -1.f : v);
    int16_t s = (int16_t)lrintf(c * 32767.f);
    fwrite(&s, 2, 1, f);
  }
  fclose(f);
}

static float midi_w0(float note) {
  return 440.f * powf(2.f, (note - 69.f) / 12.f) / kRate;
}

// Checks every render: finite, peak within range, low DC, no clicks.
static void check(const char* name, const std::vector<float>& x, float max_jump) {
  double sum = 0, sq = 0; float peak = 0, jump = 0; bool finite = true;
  size_t clipped = 0;
  for (size_t i = 0; i < x.size(); ++i) {
    if (!std::isfinite(x[i])) finite = false;
    if (fabsf(x[i]) >= 0.999f) ++clipped;
    sq += (double)x[i] * x[i];
    sum += x[i];
    peak = fmaxf(peak, fabsf(x[i]));
    if (i) jump = fmaxf(jump, fabsf(x[i] - x[i - 1]));
  }
  const double dc = sum / x.size();
  const double clip_pct = 100.0 * clipped / x.size();
  const double rms_db = 10 * log10(sq / x.size() + 1e-20);
  const bool ok = finite && peak <= 1.f && fabs(dc) < 0.02 && jump <= max_jump && clip_pct < 0.01;
  printf("  %-14s peak %.3f  rms %6.1f dB  clip %6.3f%%  dc %+.4f  max step %.3f  %s\n", name,
         peak, rms_db, clip_pct, dc, jump, ok ? "ok" : "FAIL");
  if (!ok) g_failed = true;
}

typedef void (*Setup)(SuperSaw&);
typedef float (*NoteAt)(float t);           // t in 0..1 over the render
typedef void (*Automate)(SuperSaw&, float t);

static std::vector<float> render(float seconds, Setup setup, NoteAt note, Automate automate) {
  SuperSaw s;
  s.init(12345);
  setup(s);
  s.note_on();
  const size_t total = (size_t)(seconds * kRate);
  std::vector<float> out(total);
  for (size_t i = 0; i < total; i += kBlock) {
    const uint32_t n = (uint32_t)std::min<size_t>(kBlock, total - i);
    const float t = (float)i / total;
    if (automate) automate(s, t);
    s.render(midi_w0(note(t)), 0.f, &out[i], n);
  }
  return out;
}

// Fraction of power that is NOT at harmonics of f0 (i.e. aliasing + noise).
// f0 must be an integer number of Hz and x exactly 1 s long (1 Hz bins).
static double alias_ratio(const std::vector<float>& x, int f0) {
  const int n = (int)x.size();
  double total = 0;
  for (float v : x) total += (double)v * v;
  double harm = 0;
  for (int k = f0; k < kRate / 2; k += f0) {
    const double w = 2.0 * M_PI * k / n, c = 2.0 * cos(w);
    double s1 = 0, s2 = 0;
    for (int i = 0; i < n; ++i) { double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
    const double p = s1 * s1 + s2 * s2 - c * s1 * s2;  // |X_k|^2
    harm += 2.0 * p / n;                                  // + mirror bin
  }
  return 1.0 - harm / total;
}

static std::vector<float> single_saw(int f0, bool blep) {
  std::vector<float> x(kRate);
  const float dt = (float)f0 / kRate;
  float p = 0.f;
  for (float& y : x) {
    y = 2.f * p - 1.f;
    if (blep) {
      if (p < dt) { float t = p / dt; y -= t + t - t * t - 1.f; }
      else if (p > 1.f - dt) { float t = (p - 1.f) / dt; y -= t * t + t + t + 1.f; }
    }
    p += dt; if (p >= 1.f) p -= 1.f;
  }
  return x;
}

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : "out";
  std::string mk = "mkdir -p '" + dir + "'";
  if (system(mk.c_str()) != 0) return 1;

  printf("Rendering to %s/\n", dir.c_str());
  // Max sample step allowed: a saw's own wrap is ~2 * gain; anything near 2 is a click.
  const float kJump = 1.2f;

  struct Case { const char* name; float sec; Setup setup; NoteAt note; Automate autom; };
  const Case cases[] = {
    {"sweep", 8.f,
     [](SuperSaw& s) { s.set_spread(0.5f); s.set_mix(0.5f); },
     [](float t) { return 24.f + t * 84.f; }, nullptr},
    {"note_c3", 4.f,
     [](SuperSaw& s) { s.set_spread(0.6f); s.set_mix(0.6f); },
     [](float) { return 48.f; }, nullptr},
    {"detune_ramp", 6.f,
     [](SuperSaw& s) { s.set_mix(0.7f); },
     [](float) { return 45.f; },
     [](SuperSaw& s, float t) { s.set_spread(t); }},
    {"mix_ramp", 6.f,
     [](SuperSaw& s) { s.set_spread(0.5f); },
     [](float) { return 45.f; },
     [](SuperSaw& s, float t) { s.set_mix(t); }},
    {"curve_linear", 4.f,
     [](SuperSaw& s) { s.set_curve(0.f); },
     [](float) { return 45.f; },
     [](SuperSaw& s, float t) { s.set_spread(t); }},
    {"sub_full", 4.f,
     [](SuperSaw& s) { s.set_spread(0.4f); s.set_mix(0.5f); s.set_sub_level(1.f); },
     [](float) { return 40.f; }, nullptr},
    {"phase_reset", 2.f,
     [](SuperSaw& s) { s.set_phase_mode(SuperSaw::kPhaseReset); s.set_spread(0.5f); },
     [](float) { return 57.f; }, nullptr},
  };

  for (const Case& c : cases) {
    std::vector<float> x = render(c.sec, c.setup, c.note, c.autom);
    check(c.name, x, kJump);
    write_wav(dir + "/" + c.name + ".wav", x);
  }

  // Chord: three independent voices summed, like the xd's polyphony.
  {
    std::vector<float> mix(4 * kRate, 0.f);
    const float notes[3] = {48.f, 52.f, 55.f};
    for (int v = 0; v < 3; ++v) {
      SuperSaw s; s.init(1000 + v); s.set_spread(0.6f); s.set_mix(0.6f); s.note_on();
      for (size_t i = 0; i < mix.size(); i += kBlock) {
        float buf[kBlock];
        s.render(midi_w0(notes[v]), 0.f, buf, kBlock);
        for (uint32_t j = 0; j < kBlock; ++j) mix[i + j] += buf[j] / 3.f;
      }
    }
    check("chord_ceg", mix, kJump);
    write_wav(dir + "/chord_ceg.wav", mix);
  }

  // Aliasing A/B at 2 kHz: naive saw vs PolyBLEP saw (the core used per voice).
  {
    std::vector<float> naive = single_saw(2000, false), blep = single_saw(2000, true);
    const double an = alias_ratio(naive, 2000), ab = alias_ratio(blep, 2000);
    printf("  aliasing @2kHz     naive %.2f dB  polyblep %.2f dB  (%.1f dB better)  %s\n",
           10 * log10(an), 10 * log10(ab), 10 * log10(an / ab), ab < an * 0.25 ? "ok" : "FAIL");
    if (!(ab < an * 0.25)) g_failed = true;
    write_wav(dir + "/ab_naive_2k.wav", naive);
    write_wav(dir + "/ab_polyblep_2k.wav", blep);
  }

  printf(g_failed ? "FAILED\n" : "All checks passed\n");
  return g_failed ? 1 : 0;
}
