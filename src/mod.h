// mod.h - the modulation pedal: 9 models on one stereo engine.
//
//   Chorus   two modulated delays, LFOs 90 degrees apart (L / R)
//   Flanger  short swept delay with feedback (Tweak = feedback)
//   Phaser   6 first-order allpass stages with feedback (Tweak = feedback)
//   Vibe     4 staggered allpass stages, lopsided "lamp" LFO (Tweak = throb)
//   Tremolo  amplitude, Tweak morphs sine -> square
//   Vibrato  100 % pitch wobble from a modulated delay
//   Rotary   horn + drum: Doppler and amplitude, opposite on L / R (Tweak = horn/drum)
//   Ring Mod carrier 30 Hz .. 2 kHz set by Tweak, wobbled by the LFO
//   Auto Pan equal-power panning (Tweak = shape)
// Depth and Mix are common; Speed (or a tempo division) drives the LFO.
// SPDX-License-Identifier: MIT
#pragma once
#include "common.h"
#include "dsp/delay_line.h"

namespace m6 {

enum ModModel { kChorus = 0, kFlanger, kPhaser, kVibe, kTremolo, kVibrato, kRotary, kRingMod, kAutoPan, kNumModModels };

class ModPedal
{
public:
    void prepare(float sr)
    {
        sr_ = sr;
        for (auto& d : dl_) d.prepare((int)(sr * 0.05f) + 4);   // 50 ms covers every model
        reset();
    }
    void reset()
    {
        for (auto& d : dl_) d.reset();
        for (int c = 0; c < 2; ++c) { for (auto& a : ap_[c]) a.reset(); fb_[c] = 0.0f; tone_[c].reset(); }
        lfo_.phase = 0.0f; horn_.phase = 0.0f; carrier_.phase = 0.0f;
    }

    // Once per block. rateHz > 0. depth, tweak, mix 0..1.
    void set(int model, float rateHz, float depth, float tweak, float mix)
    {
        model_ = model < 0 ? 0 : (model >= kNumModModels ? kNumModModels - 1 : model);
        depth_ = clampf(depth, 0.0f, 1.0f);
        tweak_ = clampf(tweak, 0.0f, 1.0f);
        mixT_  = clampf(mix, 0.0f, 1.0f);
        lfo_.setHz(rateHz, sr_);
        horn_.setHz(rateHz * 1.13f, sr_);              // rotary horn spins a little faster than the drum
        carrier_.setHz(30.0f * std::pow(66.0f, tweak_), sr_);
        for (int c = 0; c < 2; ++c) tone_[c].setLP(6500.0f, sr_);
    }

    void process(float& l, float& r)
    {
        const float mix = mixS_.next(mixT_);
        const float p   = lfo_.tick();
        const float inL = l, inR = r;
        float wl = inL, wr = inR;

        switch (model_)
        {
            case kChorus:
            {
                const float base = 0.012f * sr_, span = (0.0005f + 0.006f * depth_) * sr_;
                const float dl = base + span * (0.5f + 0.5f * Phasor::sine(p));
                const float dr = base + span * (0.5f + 0.5f * Phasor::sine(p + 0.25f));
                dl_[0].write(inL + fb_[0] * tweak_ * 0.35f);
                dl_[1].write(inR + fb_[1] * tweak_ * 0.35f);
                wl = fb_[0] = dl_[0].readLinear(dl);
                wr = fb_[1] = dl_[1].readLinear(dr);
                wl = tone_[0].lp(wl); wr = tone_[1].lp(wr);
                break;
            }
            case kFlanger:
            {
                const float base = 0.0006f * sr_, span = (0.0003f + 0.0045f * depth_) * sr_;
                const float t = 0.5f + 0.5f * Phasor::tri(p);
                const float tr = 0.5f + 0.5f * Phasor::tri(p + 0.08f);
                const float fb = 0.92f * (tweak_ * 2.0f - 1.0f);             // negative .. positive feedback
                dl_[0].write(inL + flushDenormal(fb_[0]) * fb);
                dl_[1].write(inR + flushDenormal(fb_[1]) * fb);
                wl = fb_[0] = dl_[0].readLinear(base + span * t);
                wr = fb_[1] = dl_[1].readLinear(base + span * tr);
                break;
            }
            case kPhaser:
            case kVibe:
            {
                const bool vibe = model_ == kVibe;
                const int  stages = vibe ? 4 : 6;
                float s = Phasor::sine(p);
                if (vibe) s = s > 0.0f ? s : s * (0.4f + 0.6f * (1.0f - tweak_));   // lopsided lamp curve
                const float sweep = 0.5f + 0.5f * s * depth_;
                const float centre = vibe ? 300.0f : 180.0f;
                const float sweepHz = centre * std::pow(vibe ? 6.0f : 12.0f, sweep);
                const float fbAmt = vibe ? 0.15f : 0.85f * tweak_;
                float cL = inL + flushDenormal(fb_[0]) * fbAmt;
                float cR = inR + flushDenormal(fb_[1]) * fbAmt;
                for (int k = 0; k < stages; ++k)
                {
                    const float spread = vibe ? (1.0f + 0.9f * (float)k) : 1.0f;   // vibe stages staggered
                    const float a = allpassCoef(sweepHz * spread, sr_);
                    cL = ap_[0][k].process(cL, a);
                    cR = ap_[1][k].process(cR, a);
                }
                fb_[0] = cL; fb_[1] = cR;
                wl = cL * (1.0f - 0.45f * fbAmt); wr = cR * (1.0f - 0.45f * fbAmt);
                if (vibe) { wl = (inL + cL) * 0.7f; wr = (inR + cR) * 0.7f; }   // vibe is a "chorus" blend inside
                break;
            }
            case kTremolo:
            {
                const float s = Phasor::sine(p);
                const float sq = s > 0.0f ? 1.0f : -1.0f;
                const float shape = lerp(s, sq, tweak_);
                const float g = 1.0f - depth_ * (0.5f + 0.5f * shape);
                wl = inL * g; wr = inR * g;
                break;
            }
            case kVibrato:
            {
                const float base = 0.004f * sr_, span = (0.0002f + 0.0035f * depth_) * sr_;
                const float d = base + span * (0.5f + 0.5f * Phasor::sine(p));
                dl_[0].write(inL); dl_[1].write(inR);
                wl = dl_[0].readLinear(d); wr = dl_[1].readLinear(d);
                break;
            }
            case kRotary:
            {
                const float hp = horn_.tick();
                const float horn = Phasor::sine(hp), drum = Phasor::sine(p);
                const float hornAmt = 1.0f - tweak_ * 0.6f;                      // Tweak leans towards the drum
                const float span = (0.0002f + 0.0012f * depth_) * sr_;
                const float base = 0.002f * sr_;
                dl_[0].write(inL); dl_[1].write(inR);
                const float hl = dl_[0].readLinear(base + span * (0.5f + 0.5f * horn));
                const float hr = dl_[1].readLinear(base + span * (0.5f - 0.5f * horn));
                const float ampL = 1.0f - depth_ * 0.45f * (0.5f + 0.5f * horn) * hornAmt - depth_ * 0.25f * (0.5f + 0.5f * drum);
                const float ampR = 1.0f - depth_ * 0.45f * (0.5f - 0.5f * horn) * hornAmt - depth_ * 0.25f * (0.5f - 0.5f * drum);
                wl = tone_[0].lp(hl) * ampL * 1.35f; wr = tone_[1].lp(hr) * ampR * 1.35f;
                break;
            }
            case kRingMod:
            {
                // The LFO wobbles the carrier's speed, so the phase stays continuous.
                const float wob = 1.0f + depth_ * 0.5f * Phasor::sine(p);
                carrier_.phase += carrier_.inc * wob;
                if (carrier_.phase >= 1.0f) carrier_.phase -= 1.0f;
                const float car = Phasor::sine(carrier_.phase);
                wl = inL * car; wr = inR * car;
                break;
            }
            case kAutoPan:
            {
                const float s = lerp(Phasor::sine(p), Phasor::tri(p), tweak_);
                float gl, gr; mpc::dsp::equalPowerPan(s * depth_, gl, gr);
                const float mono = (inL + inR) * 0.7071f;
                wl = mono * gl; wr = mono * gr;
                break;
            }
            default: break;
        }

        l = inL + (wl - inL) * mix;
        r = inR + (wr - inR) * mix;
    }

    void snapMix() { mixS_.snap(mixT_); }
    void prepareSmoothing() { mixS_.setTime(20.0f, sr_); }

private:
    float sr_ = 44100.0f;
    int   model_ = 0;
    float depth_ = 0.5f, tweak_ = 0.3f, mixT_ = 0.5f;
    Smooth mixS_;
    Phasor lfo_, horn_, carrier_;
    mpc::dsp::DelayLine dl_[2];
    Allpass1 ap_[2][6];
    float fb_[2] = {0, 0};
    OnePole tone_[2];
};

} // namespace m6
