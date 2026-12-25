// dist.h - the distortion pedal: 8 stomp-box models.
//
// Signal flow (per channel):
//   pre high-pass (model voicing) -> drive gain -> model clipper
//   -> 3-band EQ (Bass / Mid / Treble) -> anti-fizz low-pass -> Level
// SPDX-License-Identifier: MIT
#pragma once
#include "common.h"

namespace m6 {

enum DistModel { kScreamer = 0, kBluesOD, kGrit, kCrunchBox, kBigFuzz, kRoundFuzz, kOctaveFuzz, kBitWreck, kNumDistModels };

struct DistVoicing { float preHp, maxGainDb, fizzLp, midHz; };
static const DistVoicing kDistVoicing[kNumDistModels] = {
    { 720.0f, 38.0f, 6500.0f,  900.0f },  // Screamer: tight mid hump
    { 160.0f, 30.0f, 7500.0f,  800.0f },  // Blues OD: open, low gain
    { 110.0f, 46.0f, 5200.0f, 1000.0f },  // Grit: hard clip, op-amp edge
    {  90.0f, 42.0f, 6000.0f,  700.0f },  // Crunch Box: amp-like crunch
    {  60.0f, 54.0f, 5000.0f, 1000.0f },  // Big Fuzz: sustain wall, scooped
    {  40.0f, 48.0f, 5500.0f,  700.0f },  // Round Fuzz: asymmetric, woolly
    { 120.0f, 50.0f, 6500.0f, 1200.0f },  // Octave Fuzz: rectified octave up
    {  60.0f, 34.0f, 9000.0f, 1000.0f },  // Bit Wreck: crushed digital
};

class DistPedal
{
public:
    void prepare(float sr) { sr_ = sr; reset(); }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            pre_[c].reset(); post_[c].reset(); dc_[c].reset();
            for (Biquad& b : eq_[c]) b.reset();
            hold_[c] = 0.0f; holdCount_[c] = 0;
        }
    }

    // Once per block. drive 0..1, bass/mid/treble in dB, levelDb.
    void set(int model, float drive, float bassDb, float midDb, float trebleDb, float levelDb)
    {
        model_ = model < 0 ? 0 : (model >= kNumDistModels ? kNumDistModels - 1 : model);
        const DistVoicing& v = kDistVoicing[model_];
        drive_ = clampf(drive, 0.0f, 1.0f);
        gain_  = dbToGain(4.0f + drive_ * v.maxGainDb);
        // Scooped mids for the big fuzz, extra mids for the screamer.
        float midOffset = 0.0f;
        if (model_ == kBigFuzz) midOffset = -6.0f;
        if (model_ == kScreamer) midOffset = 3.0f;
        const BiquadCoeffs lo  = BiquadCoeffs::lowShelf(sr_, 140.0f, 0.7f, bassDb);
        const BiquadCoeffs mid = BiquadCoeffs::peak(sr_, v.midHz, 0.8f, midDb + midOffset);
        const BiquadCoeffs hi  = BiquadCoeffs::highShelf(sr_, 2800.0f, 0.7f, trebleDb);
        for (int c = 0; c < 2; ++c)
        {
            pre_[c].setLP(v.preHp, sr_);
            post_[c].setLP(v.fizzLp, sr_);
            dc_[c].setLP(15.0f, sr_);
            eq_[c][0].setCoeffs(lo); eq_[c][1].setCoeffs(mid); eq_[c][2].setCoeffs(hi);
        }
        // Output trim: clipped signals are hot; keep the pedal near unity.
        level_ = dbToGain(levelDb - 8.0f * drive_) * (model_ == kBitWreck ? 0.6f : 0.45f);
        // Bit Wreck: fewer bits and a lower rate as drive rises.
        bits_ = std::pow(2.0f, 12.0f - drive_ * 8.5f);
        holdLen_ = 1 + (int)(drive_ * 14.0f);
    }

    float process(float x, int c)
    {
        // Screamer keeps some clean low end under the clipped mids (like the classic circuit).
        const float lowClean = (model_ == kScreamer) ? (x - pre_[c].hp(x)) : 0.0f;
        float y = (model_ == kScreamer) ? (x - lowClean) : pre_[c].hp(x);
        y *= gain_;

        switch (model_)
        {
            case kScreamer:  y = fastTanh(y) + lowClean * 0.7f; break;
            case kBluesOD:   y = fastTanh(y + 0.15f) - 0.149f; break;                 // gentle asymmetry
            case kGrit:      y = clampf(y, -1.0f, 1.0f); y = y - 0.25f * y * y * y; break;
            case kCrunchBox: y = fastTanh(y * 0.8f + 0.1f * y * y); break;
            case kBigFuzz:   y = fastTanh(y); y = fastTanh(y * 6.0f); break;          // two stages
            case kRoundFuzz:                                                         // starved-transistor bias
                y = (y > 0.0f) ? fastTanh(y * 1.4f) : 0.7f * fastTanh(y * 0.6f);
                break;
            case kOctaveFuzz:
            {
                const float r = std::fabs(fastTanh(y * 0.5f));                        // full-wave = octave up
                y = fastTanh(y) * 0.5f + (r - 0.5f) * 1.2f;
                break;
            }
            case kBitWreck:
            {
                if (++holdCount_[c] >= holdLen_) { holdCount_[c] = 0; hold_[c] = y; }
                y = std::round(clampf(hold_[c], -1.5f, 1.5f) * bits_) / bits_;
                y = fastTanh(y);
                break;
            }
            default: break;
        }

        y = dc_[c].hp(y);
        for (Biquad& b : eq_[c]) y = b.process(y);
        y = post_[c].lp(y);
        return flushDenormal(y * level_);
    }

private:
    float sr_ = 44100.0f;
    int   model_ = 0;
    float drive_ = 0.5f, gain_ = 1.0f, level_ = 1.0f, bits_ = 256.0f;
    int   holdLen_ = 1;
    OnePole pre_[2], post_[2], dc_[2];
    Biquad  eq_[2][3];
    float hold_[2] = {0, 0};
    int   holdCount_[2] = {0, 0};
};

} // namespace m6
