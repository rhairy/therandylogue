// superrandysaw — logue SDK glue for the minilogue xd.
// Part of Randylogue. MIT License, see LICENSE.
#include "userosc.h"
#include "supersaw.h"

static randylogue::SuperSaw s_saw;
static float s_buf[64];

void OSC_INIT(uint32_t platform, uint32_t api)
{
  (void)platform;
  (void)api;
  const float r = osc_white();  // -1..1
  s_saw.init((uint32_t)((r + 1.f) * 1.0e9f) + 1u);
}

void OSC_CYCLE(const user_osc_param_t * const params, int32_t *yn, const uint32_t frames)
{
  const float w0 = osc_w0f_for_note((params->pitch) >> 8, params->pitch & 0xFF);
  const float lfo = q31_to_f32(params->shape_lfo);

  uint32_t done = 0;
  while (done < frames) {
    uint32_t n = frames - done;
    if (n > 64) n = 64;
    s_saw.render(w0, lfo, s_buf, n);
    for (uint32_t i = 0; i < n; ++i) yn[done + i] = f32_to_q31(s_buf[i]);
    done += n;
  }
}

void OSC_NOTEON(const user_osc_param_t * const params)
{
  (void)params;
  s_saw.note_on();
}

void OSC_NOTEOFF(const user_osc_param_t * const params)
{
  (void)params;
}

void OSC_PARAM(uint16_t index, uint16_t value)
{
  switch (index) {
  case k_user_osc_param_id1:  // Curve, 0-100 %
    s_saw.set_curve(value * 0.01f);
    break;
  case k_user_osc_param_id2:  // Phase, 0 = free-run, 1 = reset on note-on
    s_saw.set_phase_mode(value);
    break;
  case k_user_osc_param_id3:  // Sub, 0-100 %
    s_saw.set_sub_level(value * 0.01f);
    break;
  case k_user_osc_param_shape:       // SHAPE: detune spread (10-bit)
    s_saw.set_spread(param_val_to_f32(value));
    break;
  case k_user_osc_param_shiftshape:  // SHIFT+SHAPE: center vs side mix (10-bit)
    s_saw.set_mix(param_val_to_f32(value));
    break;
  default:
    break;
  }
}
