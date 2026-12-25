// amp.h - the amp modeler: 8 amp voicings, 5 cabinets and a small room reverb.
//
// Signal flow (per channel):
//   input high-pass (tightness) -> bright shelf -> preamp gain (Drive)
//   -> stage 1 asymmetric triode curve -> interstage low-pass
//   -> stage 2 (higher-gain models) -> tone stack (Bass / Middle / Treble)
//   -> power amp soft clip -> Presence shelf -> cabinet filters -> Amp Level
//   then a small stereo room reverb (Reverb = wet amount).
// The cabinets are filter models (no impulse responses): a resonant low end, a
// box-colour dip, a speaker presence peak and a steep top roll-off.
// SPDX-License-Identifier: MIT
#pragma once
#include "common.h"
#include <vector>
#include <algorithm>

namespace m6 {

enum AmpModel { kJazzClean = 0, kBlackPanel, kTweed, kClassA, kBritCrunch, kBritLead, kModernHi, kBassAmp, kNumAmpModels };
enum CabModel { kNoCab = 0, kCab1x12, kCab2x12, kCab4x10, kCab4x12, kNumCabs };

struct AmpVoicing
{
    float gainDb;     // preamp gain at Drive 100 %
    float tightHz;    // input high-pass
    float brightDb;   // high shelf before the gain
    float bias;       // stage 1 asymmetry
    float stage2;     // 0 = one stage, else stage 2 gain
    float midHz, midOffset, bassOffset, trebleOffset;
    float interLp;    // interstage low-pass
};
static const AmpVoicing kAmp[kNumAmpModels] = {
    //  gain  tight  bright bias  st2   midHz  midOff bassOff trebOff interLp
    { 14.0f,  50.0f,  0.0f, 0.05f, 0.0f,  600.0f,  0.0f,  1.0f, -2.0f, 6000.0f },  // Jazz Clean
    { 22.0f,  60.0f,  3.0f, 0.08f, 0.0f,  500.0f, -4.0f,  1.0f,  2.0f, 7500.0f },  // Black Panel
    { 30.0f,  70.0f,  1.0f, 0.22f, 0.0f,  700.0f,  2.0f,  0.0f,  0.0f, 5500.0f },  // Tweed
    { 32.0f,  80.0f,  4.0f, 0.15f, 0.0f, 1000.0f,  1.0f, -1.0f,  2.0f, 7000.0f },  // Class A
    { 34.0f,  90.0f,  2.0f, 0.12f, 1.8f,  800.0f,  3.0f,  0.0f,  1.0f, 6500.0f },  // Brit Crunch
    { 40.0f, 110.0f,  2.0f, 0.10f, 3.5f,  750.0f,  2.0f,  0.0f,  0.0f, 6000.0f },  // Brit Lead
    { 46.0f, 140.0f,  1.0f, 0.06f, 5.0f,  650.0f, -5.0f,  2.0f,  1.0f, 5500.0f },  // Modern Hi
    { 24.0f,  30.0f,  0.0f, 0.10f, 0.0f,  450.0f, -2.0f,  4.0f, -1.0f, 5000.0f },  // Bass Amp
};

struct CabVoicing { float hpHz, resHz, resDb, boxHz, boxDb, presHz, presDb, lpHz; };
static const CabVoicing kCab[kNumCabs] = {
    {   0.0f,   0.0f, 0.0f,   0.0f,  0.0f,    0.0f, 0.0f,     0.0f },  // No Cab (bypassed)
    { 100.0f, 130.0f, 3.0f, 450.0f, -3.0f, 2400.0f, 3.0f, 4800.0f },   // 1x12 open back
    {  85.0f, 115.0f, 3.5f, 420.0f, -3.5f, 2200.0f, 2.5f, 5200.0f },   // 2x12
    {  80.0f, 140.0f, 2.5f, 500.0f, -2.0f, 2800.0f, 3.5f, 5800.0f },   // 4x10
    {  70.0f, 100.0f, 4.5f, 400.0f, -4.0f, 2000.0f, 2.0f, 4300.0f },   // 4x12 closed
};

// A small Schroeder room (4 combs + 2 allpasses per side) for the amp's Reverb knob.
class Room
{
public:
    void prepare(float sr)
    {
        static const int combs[4] = { 1116, 1188, 1277, 1356 };
        static const int aps[2]   = { 556, 441 };
        const float k = sr / 44100.0f * 0.55f;                     // a small room
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 4; ++i) { cl_[c][i].assign((size_t)((float)(combs[i] + 23 * c) * k) + 1, 0.0f); ci_[c][i] = 0; cz_[c][i] = 0.0f; }
            for (int i = 0; i < 2; ++i) { al_[c][i].assign((size_t)((float)(aps[i] + 23 * c) * k) + 1, 0.0f); ai_[c][i] = 0; }
        }
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 4; ++i) { std::fill(cl_[c][i].begin(), cl_[c][i].end(), 0.0f); cz_[c][i] = 0.0f; }
            for (int i = 0; i < 2; ++i) std::fill(al_[c][i].begin(), al_[c][i].end(), 0.0f);
        }
    }
    float process(float x, int c)
    {
        float out = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            std::vector<float>& b = cl_[c][i]; int& idx = ci_[c][i];
            const float y = b[(size_t)idx];
            cz_[c][i] = y * 0.7f + cz_[c][i] * 0.3f;                 // damping
            b[(size_t)idx] = x + flushDenormal(cz_[c][i]) * 0.78f;
            if (++idx >= (int)b.size()) idx = 0;
            out += y;
        }
        out *= 0.25f;
        for (int i = 0; i < 2; ++i)
        {
            std::vector<float>& b = al_[c][i]; int& idx = ai_[c][i];
            const float buf = b[(size_t)idx];
            const float y = -out + buf;
            b[(size_t)idx] = out + flushDenormal(buf) * 0.5f;
            if (++idx >= (int)b.size()) idx = 0;
            out = y;
        }
        return out;
    }
private:
    std::vector<float> cl_[2][4], al_[2][2];
    int   ci_[2][4] = {}, ai_[2][2] = {};
    float cz_[2][4] = {};
};

class AmpModeler
{
public:
    void prepare(float sr) { sr_ = sr; room_.prepare(sr); reset(); }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            tight_[c].reset(); inter_[c].reset(); dc_[c].reset();
            for (Biquad& b : pre_[c]) b.reset();
            for (Biquad& b : stack_[c]) b.reset();
            for (Biquad& b : cab_[c]) b.reset();
        }
        room_.reset();
    }

    // Once per block. drive, reverb 0..1; EQ in dB.
    void set(int model, int cab, float drive, float bassDb, float midDb, float trebleDb, float presDb, float reverb, float levelDb)
    {
        model_ = model < 0 ? 0 : (model >= kNumAmpModels ? kNumAmpModels - 1 : model);
        cab_n_ = cab < 0 ? 0 : (cab >= kNumCabs ? kNumCabs - 1 : cab);
        const AmpVoicing& v = kAmp[model_];
        const float d = clampf(drive, 0.0f, 1.0f);
        gain_ = dbToGain(2.0f + d * v.gainDb);
        bias_ = v.bias;
        biasOff_ = fastTanh(v.bias);
        st2_ = v.stage2 * (0.4f + 0.6f * d);
        // Keep loudness roughly steady as Drive rises (the clippers cap the peaks).
        makeup_ = dbToGain(-7.0f * d) / (0.35f + 0.65f * std::sqrt(std::fmin(gain_, 8.0f)));
        verb_ = clampf(reverb, 0.0f, 1.0f) * 0.45f;
        level_ = dbToGain(levelDb);

        const BiquadCoeffs bright = BiquadCoeffs::highShelf(sr_, 2500.0f, 0.7f, v.brightDb * (1.0f - 0.6f * d));
        const BiquadCoeffs lo  = BiquadCoeffs::lowShelf(sr_, 110.0f, 0.7f, bassDb + v.bassOffset);
        const BiquadCoeffs mid = BiquadCoeffs::peak(sr_, v.midHz, 0.7f, midDb + v.midOffset);
        const BiquadCoeffs hi  = BiquadCoeffs::highShelf(sr_, 2600.0f, 0.7f, trebleDb + v.trebleOffset);
        const BiquadCoeffs pres = BiquadCoeffs::highShelf(sr_, 4200.0f, 0.7f, presDb);
        const CabVoicing& k = kCab[cab_n_];
        for (int c = 0; c < 2; ++c)
        {
            tight_[c].setLP(v.tightHz, sr_);
            inter_[c].setLP(v.interLp, sr_);
            dc_[c].setLP(12.0f, sr_);
            pre_[c][0].setCoeffs(bright);
            stack_[c][0].setCoeffs(lo); stack_[c][1].setCoeffs(mid); stack_[c][2].setCoeffs(hi); stack_[c][3].setCoeffs(pres);
            if (cab_n_ != kNoCab)
            {
                cab_[c][0].setCoeffs(BiquadCoeffs::highpass(sr_, k.hpHz, 0.8f));
                cab_[c][1].setCoeffs(BiquadCoeffs::peak(sr_, k.resHz, 1.4f, k.resDb));
                cab_[c][2].setCoeffs(BiquadCoeffs::peak(sr_, k.boxHz, 1.0f, k.boxDb));
                cab_[c][3].setCoeffs(BiquadCoeffs::peak(sr_, k.presHz, 1.2f, k.presDb));
                cab_[c][4].setCoeffs(BiquadCoeffs::lowpass(sr_, k.lpHz, 0.8f));
                cab_[c][5].setCoeffs(BiquadCoeffs::lowpass(sr_, k.lpHz * 1.15f, 0.6f));
            }
        }
    }

    void process(float& l, float& r)
    {
        float io[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            float x = tight_[c].hp(io[c]);
            x = pre_[c][0].process(x) * gain_;
            x = fastTanh(x + bias_) - biasOff_;                     // stage 1: asymmetric triode
            x = inter_[c].lp(x);
            if (st2_ > 0.0f) x = fastTanh(x * st2_ - bias_ * 0.5f) + fastTanh(bias_ * 0.5f);
            x = dc_[c].hp(x);
            for (int i = 0; i < 4; ++i) x = stack_[c][i].process(x);
            x = mpc::dsp::softClip(x * 0.8f) * 1.1f;                  // power amp
            if (cab_n_ != kNoCab) for (Biquad& b : cab_[c]) x = b.process(x);
            io[c] = flushDenormal(x * makeup_ * level_);
        }
        if (verb_ > 0.001f)
        {
            const float send = 0.5f * (io[0] + io[1]);
            const float rl = room_.process(send, 0), rr = room_.process(send, 1);
            io[0] += rl * verb_; io[1] += rr * verb_;
        }
        l = io[0]; r = io[1];
    }

private:
    float sr_ = 44100.0f;
    int   model_ = 0, cab_n_ = kCab2x12;
    float gain_ = 1.0f, bias_ = 0.0f, biasOff_ = 0.0f, st2_ = 0.0f, makeup_ = 1.0f, verb_ = 0.0f, level_ = 1.0f;
    OnePole tight_[2], inter_[2], dc_[2];
    Biquad pre_[2][1], stack_[2][4], cab_[2][6];
    Room room_;
};

} // namespace m6
