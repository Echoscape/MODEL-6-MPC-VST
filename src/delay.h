// delay.h - the delay pedal: 9 echo models, up to 4 s, free or tempo-synced.
//
//   Digital    clean repeats; Tone darkens them, Mod adds a slight chorus
//   Tape Echo  wow and flutter (Mod), saturating, darkening repeats
//   Analog     bucket-brigade style: dark, gritty, a little wobble
//   Multi-Head three playback heads at 1/3, 2/3 and 1 x Time (Mod = early heads level)
//   Ping Pong  repeats bounce left / right
//   Reverse    each Time-long slice plays backwards, crossfaded
//   Lo-Res     bit- and rate-crushed repeats (Mod = how crushed)
//   Sweep      a band-pass sweeps across the repeats (Mod = sweep depth)
//   Ducking    repeats duck while you play, swell in the gaps (Mod = how much)
// Repeats = feedback, Mix = wet level (dry stays full until 50 %, then fades).
// SPDX-License-Identifier: MIT
#pragma once
#include "common.h"
#include "dsp/delay_line.h"

namespace m6 {

enum DelayModel { kDigital = 0, kTapeEcho, kAnalog, kMultiHead, kPingPong, kReverse, kLoRes, kSweep, kDucking, kNumDelayModels };

class DelayPedal
{
public:
    static constexpr float kMaxSeconds = 4.0f;

    void prepare(float sr)
    {
        sr_ = sr;
        maxSamples_ = (int)(sr * kMaxSeconds) + 8;
        for (auto& d : dl_) d.prepare(maxSamples_ + (int)(sr * 0.02f));
        timeS_.setTime(120.0f, sr);              // time changes glide, like turning a tape knob
        mixS_.setTime(25.0f, sr);
        duck_.set(5.0f, 250.0f, sr);
        for (auto& s : sweep_) s.setSampleRate(sr);
        reset();
    }
    void reset()
    {
        for (auto& d : dl_) d.reset();
        for (int c = 0; c < 2; ++c) { lp_[c].reset(); hp_[c].reset(); sweep_[c].reset(); hold_[c] = 0.0f; }
        wow_.phase = 0.0f; flutter_.phase = 0.3f; sweepLfo_.phase = 0.0f;
        revCount_ = 0.0f; holdN_ = 0; duck_.reset();
        timeS_.snap(timeT_);
    }

    // Once per block. timeSamples > 0; repeats, tone, mod, mix 0..1.
    void set(int model, float timeSamples, float repeats, float tone, float mod, float mix)
    {
        model_ = model < 0 ? 0 : (model >= kNumDelayModels ? kNumDelayModels - 1 : model);
        const float maxT = (model_ == kReverse) ? 0.5f * (float)maxSamples_ - 4.0f : (float)maxSamples_ - 4.0f;
        timeT_ = clampf(timeSamples, 16.0f, maxT);
        fb_  = clampf(repeats, 0.0f, 1.0f) * 0.97f;
        mod_ = clampf(mod, 0.0f, 1.0f);
        mixT_ = clampf(mix, 0.0f, 1.0f);
        float toneHz = 1200.0f * std::pow(14.0f, clampf(tone, 0.0f, 1.0f));      // 1.2 .. 16.8 kHz
        if (model_ == kAnalog) toneHz = std::fmin(toneHz, 3800.0f);
        if (model_ == kTapeEcho) toneHz = std::fmin(toneHz, 7000.0f);
        for (int c = 0; c < 2; ++c) { lp_[c].setLP(toneHz, sr_); hp_[c].setLP(model_ == kTapeEcho ? 140.0f : 60.0f, sr_); }
        wow_.setHz(0.6f, sr_); flutter_.setHz(7.5f, sr_); sweepLfo_.setHz(0.35f, sr_);
        bits_ = std::pow(2.0f, 10.0f - mod_ * 6.5f);
        holdLen_ = 1 + (int)(mod_ * 10.0f);
    }
    void snap() { timeS_.snap(timeT_); mixS_.snap(mixT_); }

    void process(float& l, float& r)
    {
        const float t   = timeS_.next(timeT_);
        const float mix = mixS_.next(mixT_);
        const float inL = l, inR = r;
        float wl = 0.0f, wr = 0.0f;

        switch (model_)
        {
            case kReverse:
            {
                // Two read heads half a slice apart; each plays its slice backwards under a sin^2 window.
                const float len = t;
                revCount_ += 1.0f; if (revCount_ >= len) revCount_ -= len;
                const float c0 = revCount_, c1 = std::fmod(revCount_ + 0.5f * len, len);
                const float w0 = 0.5f - 0.5f * fastSin01(c0 / len + 0.25f);         // sin^2(pi c0 / len)
                const float w1 = 1.0f - w0;
                float out[2];
                const float in[2] = { inL, inR };
                for (int c = 0; c < 2; ++c)
                {
                    const float a = dl_[c].readLinear(2.0f * c0 + 1.0f), b = dl_[c].readLinear(2.0f * c1 + 1.0f);
                    out[c] = a * w0 + b * w1;
                    dl_[c].write(in[c] + flushDenormal(lp_[c].lp(out[c])) * fb_ * 0.85f);
                }
                wl = out[0]; wr = out[1];
                break;
            }
            case kPingPong:
            {
                const float mono = 0.5f * (inL + inR);
                const float a = dl_[0].readLinear(t), b = dl_[1].readLinear(t);
                dl_[0].write(mono + flushDenormal(lp_[1].lp(b)) * fb_);
                dl_[1].write(flushDenormal(lp_[0].lp(a)));
                wl = a; wr = b;
                break;
            }
            default:
            {
                // Read position wobble for tape / analog / digital chorus.
                float wob = 0.0f;
                if (model_ == kTapeEcho)
                    wob = mod_ * (0.0035f * sr_ * Phasor::sine(wow_.tick()) + 0.0004f * sr_ * Phasor::sine(flutter_.tick()));
                else if (model_ == kAnalog)
                    wob = (0.0008f + 0.0015f * mod_) * sr_ * Phasor::sine(wow_.tick());
                else if (model_ == kDigital)
                    wob = mod_ * 0.0012f * sr_ * Phasor::sine(wow_.tick());
                if (model_ == kSweep && --ctl_ <= 0)
                {
                    ctl_ = 16;   // sweep coefficients at a 16-sample control rate
                    const float sw = Phasor::sine(sweepLfo_.phase);
                    const float hz = 900.0f * std::pow(5.0f, sw * (0.3f + 0.7f * mod_));
                    sweep_[0].set(hz, 0.55f); sweep_[1].set(hz, 0.55f);
                }
                if (model_ == kSweep) sweepLfo_.tick();
                bool takeHold = false;
                if (model_ == kLoRes && ++holdN_ >= holdLen_) { holdN_ = 0; takeHold = true; }
                const float d = duck_.process(0.5f * (inL + inR));
                const float in[2] = { inL, inR };
                float out[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float rt = t + (c ? -wob : wob) + 2.0f;
                    float y = dl_[c].readLinear(rt);
                    if (model_ == kMultiHead)
                        y = 0.55f * y + mod_ * 0.5f * (dl_[c].readLinear(t * 0.3333f + 2.0f) + dl_[c].readLinear(t * 0.6667f + 2.0f));
                    // Feedback path colouring.
                    float f = lp_[c].lp(y);
                    f = hp_[c].hp(f);
                    if (model_ == kTapeEcho || model_ == kAnalog) f = fastTanh(f * 1.3f) * 0.78f;
                    if (model_ == kLoRes)
                    {
                        if (takeHold) hold_[c] = f;
                        f = std::round(hold_[c] * bits_) / bits_;
                    }
                    dl_[c].write(in[c] + flushDenormal(f) * fb_);
                    out[c] = (model_ == kLoRes) ? f : y;
                    if (model_ == kSweep)
                    {
                        float lp, bp, hp; sweep_[c].processAll(y, lp, bp, hp);
                        out[c] = bp * 1.6f;
                    }
                    if (model_ == kDucking) out[c] *= 1.0f / (1.0f + mod_ * 18.0f * d);
                }
                wl = out[0]; wr = out[1];
                break;
            }
        }

        const float dryG = mix < 0.5f ? 1.0f : 2.0f * (1.0f - mix);
        const float wetG = mix < 0.5f ? 2.0f * mix : 1.0f;
        l = inL * dryG + wl * wetG;
        r = inR * dryG + wr * wetG;
    }

private:
    float sr_ = 44100.0f;
    int   model_ = 0, maxSamples_ = 1;
    float timeT_ = 1000.0f, fb_ = 0.4f, mod_ = 0.2f, mixT_ = 0.3f, bits_ = 256.0f;
    int   holdLen_ = 1, holdN_ = 0, ctl_ = 0;
    Smooth timeS_, mixS_;
    mpc::dsp::DelayLine dl_[2];
    OnePole lp_[2], hp_[2];
    mpc::dsp::SVF sweep_[2];
    Phasor wow_, flutter_, sweepLfo_;
    Envelope duck_;
    float hold_[2] = {0, 0};
    float revCount_ = 0.0f;
};

} // namespace m6
