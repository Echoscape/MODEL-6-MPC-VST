// filter.h - the filter pedal: 8 models on a resonant state-variable filter.
//
//   Env Up     envelope opens a low-pass upwards from Freq (Sens = range)
//   Env Down   envelope closes it downwards from far above Freq
//   Auto Wah   LFO sweeps a band-pass around Freq (Sens = sweep width)
//   Step Wah   random steps at the Speed rate (sample & hold) on a resonant low-pass
//   Talk Box   two formant band-passes morph a-e-i-o-u with the envelope; Freq shifts the voice
//   Slow Sweep each new note triggers a rising sweep that takes 1 / Speed seconds
//   Synth Oct  squared-up signal plus a sub octave, through an envelope low-pass
//   Throb      LFO chops volume and flips the filter between Freq and 4 x Freq
// Q is resonance, Mix blends the dry signal back in.
// SPDX-License-Identifier: MIT
#pragma once
#include "common.h"
#include "dsp/svf.h"

namespace m6 {

enum FiltModel { kEnvUp = 0, kEnvDown, kAutoWah, kStepWah, kTalkBox, kSlowSweep, kSynthOct, kThrob, kNumFiltModels };

class FilterPedal
{
public:
    void prepare(float sr)
    {
        sr_ = sr;
        for (int c = 0; c < 2; ++c) { svf_[c].setSampleRate(sr); f1_[c].setSampleRate(sr); f2_[c].setSampleRate(sr); }
        env_.set(4.0f, 90.0f, sr);
        gate_.set(1.0f, 30.0f, sr);
        stepSmooth_.setTime(8.0f, sr);
        cutSmooth_.setTime(3.0f, sr);
        mixS_.setTime(20.0f, sr);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { svf_[c].reset(); f1_[c].reset(); f2_[c].reset(); sq_[c] = 1.0f; flip_[c] = 1.0f; prev_[c] = 0.0f; }
        env_.reset(); gate_.reset();
        lfo_.phase = 0.0f; step_ = 0.5f; sweepPos_ = 1.0f; armed_ = true;
        cutSmooth_.snap(freq_);
    }

    // Once per block. freqHz 80..5000, q, sens, mix 0..1, speedHz 0.1..10.
    void set(int model, float freqHz, float q, float sens, float speedHz, float mix)
    {
        model_ = model < 0 ? 0 : (model >= kNumFiltModels ? kNumFiltModels - 1 : model);
        freq_  = clampf(freqHz, 40.0f, 8000.0f);
        res_   = clampf(q, 0.0f, 1.0f) * 0.92f;
        sens_  = clampf(sens, 0.0f, 1.0f);
        mixT_  = clampf(mix, 0.0f, 1.0f);
        speed_ = clampf(speedHz, 0.05f, 20.0f);
        lfo_.setHz(speed_, sr_);
        sweepInc_ = speed_ / sr_;
    }
    void snapMix() { mixS_.snap(mixT_); }

    void process(float& l, float& r)
    {
        const float mix = mixS_.next(mixT_);
        const float inL = l, inR = r;
        const float mono = 0.5f * (inL + inR);
        const float e = env_.process(mono);
        const float eN = clampf(e * (1.0f + sens_ * 14.0f), 0.0f, 1.0f);   // Sens scales the envelope
        const float p = lfo_.tick();

        // Per-sample state (cheap), then filter coefficients at a 16-sample control rate.
        float amp = 1.0f;
        if (model_ == kStepWah && p < lfo_.inc) step_ = rng_.next01();          // new random step each cycle
        const float stepS = stepSmooth_.next(step_);
        if (model_ == kSlowSweep)
        {
            const float g = gate_.process(mono);
            if (armed_ && g > 0.05f) { sweepPos_ = 0.0f; armed_ = false; }       // a new note
            if (g < 0.01f) armed_ = true;
            if (sweepPos_ < 1.0f) sweepPos_ += sweepInc_;
            amp = 1.0f - sens_ * (1.0f - clampf(sweepPos_, 0.0f, 1.0f));         // Sens = volume swell
        }
        if (model_ == kThrob) amp = 1.0f - sens_ * (0.5f - 0.5f * Phasor::sine(p));
        const int mode = (model_ == kAutoWah) ? 1 : 0;   // 0 low-pass, 1 band-pass

        if (--ctl_ <= 0)
        {
            ctl_ = 16;
            float cutoff = freq_;
            switch (model_)
            {
                case kEnvUp:     cutoff = freq_ * std::pow(2.0f, eN * 5.5f); break;
                case kEnvDown:   cutoff = freq_ * 16.0f * std::pow(2.0f, -eN * 4.5f); break;
                case kAutoWah:   cutoff = freq_ * std::pow(2.0f, Phasor::sine(p) * (0.5f + 2.5f * sens_)); break;
                case kStepWah:   cutoff = freq_ * std::pow(2.0f, (stepS - 0.3f) * (1.0f + 4.0f * sens_)); break;
                case kSlowSweep: cutoff = 90.0f * std::pow(freq_ * 8.0f / 90.0f, clampf(sweepPos_, 0.0f, 1.0f)); break;
                case kSynthOct:  cutoff = freq_ * std::pow(2.0f, eN * 4.0f); break;
                case kThrob:     cutoff = Phasor::sine(p) > 0.0f ? freq_ * 4.0f : freq_; break;
                default: break;
            }
            cutTarget_ = clampf(cutoff, 40.0f, 0.45f * sr_);
            const float cut = cutSmooth_.v;
            svf_[0].set(cut, res_); svf_[1].set(cut, res_);
            if (model_ == kTalkBox)
            {
                // Formants for a, e, i, o, u (F1, F2) in Hz; the envelope walks through them.
                static const float F[5][2] = { {800, 1150}, {400, 1600}, {300, 2300}, {450, 800}, {325, 700} };
                const float pos = clampf(eN * 4.0f, 0.0f, 3.999f);
                const int   i = (int)pos; const float t = pos - (float)i;
                const float shift = freq_ / 500.0f;
                const float f1 = lerp(F[i][0], F[i + 1][0], t) * shift, f2 = lerp(F[i][1], F[i + 1][1], t) * shift;
                const float qq = 0.55f + res_ * 0.4f;
                for (int c = 0; c < 2; ++c) { f1_[c].set(f1, qq); f2_[c].set(f2, qq); }
            }
        }
        cutSmooth_.next(cutTarget_);

        float wl, wr;
        if (model_ == kTalkBox)
        {
            float lp, bp, hp, out[2];
            const float in[2] = { inL, inR };
            for (int c = 0; c < 2; ++c)
            {
                f1_[c].processAll(in[c], lp, bp, hp); float y = bp;
                f2_[c].processAll(in[c], lp, bp, hp); y += 0.7f * bp;
                out[c] = y * 1.2f;
            }
            wl = out[0]; wr = out[1];
        }
        else
        {
            float src[2] = { inL, inR };
            if (model_ == kSynthOct)
            {
                // Square it up and add a flip-flop sub octave, gated by the envelope so silence stays silent.
                for (int c = 0; c < 2; ++c)
                {
                    const float x = src[c];
                    if (prev_[c] <= 0.0f && x > 0.0f) flip_[c] = -flip_[c];
                    prev_[c] = x;
                    sq_[c] = x > 0.002f ? 1.0f : (x < -0.002f ? -1.0f : sq_[c]);
                    const float lvl = clampf(e * 2.0f, 0.0f, 0.25f);
                    src[c] = (sq_[c] * 0.5f + flip_[c] * 0.6f) * lvl;
                }
            }
            float lp, bp, hp;
            svf_[0].processAll(src[0], lp, bp, hp); wl = mode ? bp * 1.6f : lp;
            svf_[1].processAll(src[1], lp, bp, hp); wr = mode ? bp * 1.6f : lp;
        }

        wl *= amp; wr *= amp;
        l = inL + (wl - inL) * mix;
        r = inR + (wr - inR) * mix;
    }

private:
    float sr_ = 44100.0f;
    int   model_ = 0;
    float freq_ = 500.0f, res_ = 0.5f, sens_ = 0.5f, mixT_ = 1.0f, speed_ = 2.0f, sweepInc_ = 0.0f;
    mpc::dsp::SVF svf_[2], f1_[2], f2_[2];
    Envelope env_, gate_;
    Phasor lfo_;
    Rng rng_;
    Smooth stepSmooth_, cutSmooth_, mixS_;
    float step_ = 0.5f, sweepPos_ = 1.0f, cutTarget_ = 500.0f;
    int   ctl_ = 0;
    bool  armed_ = true;
    float sq_[2] = {1, 1}, flip_[2] = {1, 1}, prev_[2] = {0, 0};
};

} // namespace m6
