// Model 6 - a five-pedal modeling board for the MPC, by ECHOSCAPE.
//
// Five original effect engines in the spirit of the classic green / purple /
// orange / yellow / blue modeling stomp boxes (no third-party code, samples or
// impulse responses):
//
//   DIST    8 drive, distortion and fuzz models with Bass / Mid / Treble    (dist.h)
//   MOD     9 chorus / flanger / phaser / vibe / tremolo / vibrato / rotary /
//           ring mod / auto-pan models                                    (mod.h)
//   FILTER  8 envelope, auto-wah, step, talk box, slow sweep, synth octave
//           and throb models                                              (filter.h)
//   DELAY   9 echo models up to 4 s, free or synced to the MPC tempo      (delay.h)
//   AMP     8 amp voicings, 5 cabinets and a room reverb                  (amp.h)
//
// Signal flow:
//   in -> Input gain -> [Dist -> Filter] or [Filter -> Dist] (Order)
//      -> Amp -> Mod -> Delay -> global Mix with the dry input -> Volume -> out
// Each pedal has an On switch; a switched-off pedal is a clean bypass.
// SPDX-License-Identifier: MIT

#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/tempo.h"

#include "common.h"
#include "dist.h"
#include "mod.h"
#include "filter.h"
#include "delay.h"
#include "amp.h"

#include <cmath>
#include <vector>

namespace {

// Parameter order is permanent once projects exist: append new ones at the end.
enum ParamIndex
{
    // Global (BOARD page)
    kVolume = 0,     // dB, output level (parameter 0: harmless when the host nudges it)
    kInput,          // dB, gain into the board
    kMix,            // %, whole board wet vs dry
    kOrder,          // Dist>Filter / Filter>Dist
    kDistOn, kModOn, kFiltOn, kDlyOn, kAmpOn,
    // DIST
    kDistModel, kDistDrive, kDistBass, kDistMid, kDistTreble, kDistLevel,
    // MOD
    kModModel, kModSpeed, kModDepth, kModTweak, kModMix, kModSync,
    // FILTER
    kFiltModel, kFiltFreq, kFiltQ, kFiltSens, kFiltSpeed, kFiltMix,
    // DELAY
    kDlyModel, kDlySync, kDlyTime, kDlyDiv, kDlyRepeats, kDlyTone, kDlyMod, kDlyMix,
    // AMP
    kAmpModel, kAmpCab, kAmpDrive, kAmpBass, kAmpMid, kAmpTreble, kAmpPres, kAmpVerb, kAmpLevel,
    kNumParams
};

// Mod Sync divisions, in quarter-note beats ("Off" = use Speed).
const float kModSyncBeats[] = { 0.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.33333f, 0.25f, 0.16667f };

} // namespace

class Model6 : public mpc::Plugin
{
public:
    Model6() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        // --- Global --------------------------------------------------------
        addParam(floatParam("volume", "Volume", -24.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("input", "Input", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        addParam(choiceParam("order", "Order", {"Dist>Filt", "Filt>Dist"}, 0));
        addParam(boolParam("dist_on", "Dist On", false));
        addParam(boolParam("mod_on", "Mod On", false));
        addParam(boolParam("filt_on", "Filter On", false));
        addParam(boolParam("dly_on", "Delay On", true));
        addParam(boolParam("amp_on", "Amp On", true));
        // --- DIST ----------------------------------------------------------
        addParam(choiceParam("dist_model", "Dist Model",
                             {"Screamer", "Blues OD", "Grit", "Crunch Box", "Big Fuzz", "Round Fuzz", "Octave Fuzz", "Bit Wreck"}, 0));
        addParam(floatParam("dist_drive", "Drive", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("dist_bass", "Dist Bass", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("dist_mid", "Dist Mid", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("dist_treble", "Dist Treble", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("dist_level", "Dist Level", -24.0f, 12.0f, 0.0f, "dB", 1));
        // --- MOD -----------------------------------------------------------
        addParam(choiceParam("mod_model", "Mod Model",
                             {"Chorus", "Flanger", "Phaser", "Vibe", "Tremolo", "Vibrato", "Rotary", "Ring Mod", "Auto Pan"}, 0));
        addParam(logParam("mod_speed", "Speed", 0.05f, 12.0f, 0.8f, "Hz", 2));
        addParam(floatParam("mod_depth", "Depth", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam("mod_tweak", "Tweak", 0.0f, 100.0f, 30.0f, "%", 0));
        addParam(floatParam("mod_mix", "Mod Mix", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(choiceParam("mod_sync", "Mod Sync", {"Off", "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T"}, 0));
        // --- FILTER --------------------------------------------------------
        addParam(choiceParam("filt_model", "Filter Model",
                             {"Env Up", "Env Down", "Auto Wah", "Step Wah", "Talk Box", "Slow Sweep", "Synth Oct", "Throb"}, 0));
        addParam(logParam("filt_freq", "Freq", 80.0f, 5000.0f, 400.0f, "Hz", 0));
        addParam(floatParam("filt_q", "Q", 0.0f, 100.0f, 60.0f, "%", 0));
        addParam(floatParam("filt_sens", "Sens", 0.0f, 100.0f, 60.0f, "%", 0));
        addParam(logParam("filt_speed", "Filt Speed", 0.1f, 10.0f, 2.0f, "Hz", 2));
        addParam(floatParam("filt_mix", "Filter Mix", 0.0f, 100.0f, 100.0f, "%", 0));
        // --- DELAY ---------------------------------------------------------
        addParam(choiceParam("dly_model", "Delay Model",
                             {"Digital", "Tape Echo", "Analog", "Multi-Head", "Ping Pong", "Reverse", "Lo-Res", "Sweep", "Ducking"}, 1));
        addParam(choiceParam("dly_sync", "Dly Sync", {"Free", "Sync"}, 1));
        addParam(logParam("dly_time", "Time", 20.0f, 2000.0f, 375.0f, "ms", 0));
        addParam(choiceParam("dly_div", "Division", dsp::divisionNames(), 9));      // 1/8D
        addParam(floatParam("dly_repeats", "Repeats", 0.0f, 100.0f, 35.0f, "%", 0));
        addParam(floatParam("dly_tone", "Dly Tone", 0.0f, 100.0f, 55.0f, "%", 0));
        addParam(floatParam("dly_mod", "Dly Mod", 0.0f, 100.0f, 25.0f, "%", 0));
        addParam(floatParam("dly_mix", "Delay Mix", 0.0f, 100.0f, 25.0f, "%", 0));
        // --- AMP -----------------------------------------------------------
        addParam(choiceParam("amp_model", "Amp Model",
                             {"Jazz Clean", "Black Panel", "Tweed", "Class A", "Brit Crunch", "Brit Lead", "Modern Hi", "Bass Amp"}, 1));
        addParam(choiceParam("amp_cab", "Cab", {"No Cab", "1x12", "2x12", "4x10", "4x12"}, 2));
        addParam(floatParam("amp_drive", "Amp Drive", 0.0f, 100.0f, 25.0f, "%", 0));
        addParam(floatParam("amp_bass", "Bass", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("amp_mid", "Middle", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("amp_treble", "Treble", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("amp_pres", "Presence", -12.0f, 12.0f, 0.0f, "dB", 1));
        addParam(floatParam("amp_verb", "Reverb", 0.0f, 100.0f, 15.0f, "%", 0));
        addParam(floatParam("amp_level", "Amp Level", -24.0f, 12.0f, 0.0f, "dB", 1));

        addPrograms();
    }

    void prepare(double sampleRate, int maxBlockSize) override
    {
        (void)maxBlockSize;
        sr_ = (float)sampleRate;
        dist_.prepare(sr_);
        mod_.prepare(sr_); mod_.prepareSmoothing();
        filt_.prepare(sr_);
        dly_.prepare(sr_);
        amp_.prepare(sr_);
        volS_.setTime(20.0f, sr_); inS_.setTime(20.0f, sr_); mixS_.setTime(20.0f, sr_);
        for (auto& s : onS_) s.setTime(8.0f, sr_);
        reset();
    }

    void reset() override
    {
        dist_.reset(); mod_.reset(); filt_.reset(); dly_.reset(); amp_.reset();
        mpc::Transport t;   // no transport yet: use the defaults (120 BPM)
        updateEngines(t);
        mod_.snapMix(); filt_.snapMix(); dly_.snap();
        volS_.snap(m6::dbToGain(get(kVolume)));
        inS_.snap(m6::dbToGain(get(kInput)));
        mixS_.snap(get(kMix) * 0.01f);
        for (int i = 0; i < 5; ++i) onS_[i].snap(getBool(kDistOn + i) ? 1.0f : 0.0f);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        if (ctx.numOutputs < 1 || ctx.outputs == nullptr) return;
        updateEngines(ctx.transport);

        const float volT = m6::dbToGain(get(kVolume));
        const float inT  = m6::dbToGain(get(kInput));
        const float mixT = get(kMix) * 0.01f;
        const bool  filtFirst = getInt(kOrder) == 1;
        float onT[5];
        for (int i = 0; i < 5; ++i) onT[i] = getBool(kDistOn + i) ? 1.0f : 0.0f;

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;
        const float* inL = (ctx.inputs && ctx.numInputs > 0) ? ctx.inputs[0] : nullptr;
        const float* inR = (ctx.inputs && ctx.numInputs > 1) ? ctx.inputs[1] : inL;

        for (int i = 0; i < n; ++i)
        {
            const float dl = inL ? inL[i] : 0.0f;
            const float dr = inR ? inR[i] : dl;
            const float g = inS_.next(inT);
            float l = dl * g, r = dr * g;

            // Each pedal crossfades with its bypass, so footswitches never click.
            float on[5];
            for (int k = 0; k < 5; ++k) on[k] = onS_[k].next(onT[k]);

            if (filtFirst) { runFilter(l, r, on[2]); runDist(l, r, on[0]); }
            else           { runDist(l, r, on[0]);   runFilter(l, r, on[2]); }
            runAmp(l, r, on[4]);
            runMod(l, r, on[1]);
            runDelay(l, r, on[3]);

            const float mix = mixS_.next(mixT), vol = volS_.next(volT);
            l = (dl + (l - dl) * mix) * vol;
            r = (dr + (r - dr) * mix) * vol;
            outL[i] = mpc::dsp::sanitize(l);
            if (outR) outR[i] = mpc::dsp::sanitize(r);
        }
    }

private:
    // --- one bypassable stage each ---------------------------------------------
    void runDist(float& l, float& r, float on)
    {
        if (on <= 0.0f) return;
        const float pl = dist_.process(l, 0), pr = dist_.process(r, 1);
        l += (pl - l) * on; r += (pr - r) * on;
    }
    void runFilter(float& l, float& r, float on)
    {
        if (on <= 0.0f) return;
        float pl = l, pr = r; filt_.process(pl, pr);
        l += (pl - l) * on; r += (pr - r) * on;
    }
    void runAmp(float& l, float& r, float on)
    {
        if (on <= 0.0f) return;
        float pl = l, pr = r; amp_.process(pl, pr);
        l += (pl - l) * on; r += (pr - r) * on;
    }
    void runMod(float& l, float& r, float on)
    {
        if (on <= 0.0f) return;
        float pl = l, pr = r; mod_.process(pl, pr);
        l += (pl - l) * on; r += (pr - r) * on;
    }
    void runDelay(float& l, float& r, float on)
    {
        // The delay keeps running while off so its echoes do not restart from silence;
        // the bypass only stops new input reaching the wet signal via the crossfade.
        float pl = l, pr = r; dly_.process(pl, pr);
        l += (pl - l) * on; r += (pr - r) * on;
    }

    // Reads every pedal's parameters once per block.
    void updateEngines(const mpc::Transport& tr)
    {
        const double bpm = tr.tempoValid ? tr.bpm : 120.0;
        dist_.set(getInt(kDistModel), get(kDistDrive) * 0.01f, get(kDistBass), get(kDistMid), get(kDistTreble), get(kDistLevel));

        float rate = get(kModSpeed);
        const int sync = getInt(kModSync);
        if (sync > 0 && sync < (int)(sizeof(kModSyncBeats) / sizeof(float)))
            rate = mpc::dsp::beatsToHz(kModSyncBeats[sync], bpm);
        mod_.set(getInt(kModModel), rate, get(kModDepth) * 0.01f, get(kModTweak) * 0.01f, get(kModMix) * 0.01f);

        filt_.set(getInt(kFiltModel), get(kFiltFreq), get(kFiltQ) * 0.01f, get(kFiltSens) * 0.01f,
                  get(kFiltSpeed), get(kFiltMix) * 0.01f);

        float timeSamples = get(kDlyTime) * 0.001f * sr_;
        if (getInt(kDlySync) == 1)
            timeSamples = mpc::dsp::beatsToSamples(mpc::dsp::divisionBeats(getInt(kDlyDiv)), bpm, sr_);
        dly_.set(getInt(kDlyModel), timeSamples, get(kDlyRepeats) * 0.01f, get(kDlyTone) * 0.01f,
                 get(kDlyMod) * 0.01f, get(kDlyMix) * 0.01f);

        amp_.set(getInt(kAmpModel), getInt(kAmpCab), get(kAmpDrive) * 0.01f, get(kAmpBass), get(kAmpMid),
                 get(kAmpTreble), get(kAmpPres), get(kAmpVerb) * 0.01f, get(kAmpLevel));
    }

    // --- built-in presets ------------------------------------------------------
    std::vector<float> defaults() const
    {
        std::vector<float> v((size_t)kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = param(i).def;
        return v;
    }
    void addPrograms()
    {
        struct Set { int p; float v; };
        auto prog = [this](const char* name, std::initializer_list<Set> sets)
        {
            std::vector<float> v = defaults();
            for (const Set& s : sets) v[(size_t)s.p] = s.v;
            addProgram(name, v);
        };
        prog("Clean Slate", {});
        prog("Hyperpop Crunch", { {kVolume, -1.5f},  {kDistOn, 1}, {kDistModel, 3}, {kDistDrive, 70}, {kDistTreble, 4},
                                  {kAmpModel, 4}, {kAmpDrive, 45}, {kAmpCab, 4},
                                  {kModOn, 1}, {kModModel, 1}, {kModSpeed, 0.3f}, {kModDepth, 70}, {kModTweak, 80}, {kModMix, 40},
                                  {kDlyModel, 4}, {kDlyDiv, 7}, {kDlyMix, 20} });
        prog("Slushwave Haze", { {kVolume, 8.0f},  {kModOn, 1}, {kModModel, 0}, {kModSpeed, 0.25f}, {kModDepth, 85}, {kModMix, 60},
                                 {kFiltOn, 1}, {kFiltModel, 1}, {kFiltFreq, 900}, {kFiltSens, 30}, {kFiltMix, 60},
                                 {kAmpModel, 0}, {kAmpVerb, 55}, {kAmpTreble, -4},
                                 {kDlyModel, 1}, {kDlyDiv, 10}, {kDlyRepeats, 55}, {kDlyMod, 60}, {kDlyTone, 30}, {kDlyMix, 40} });
        prog("Funk Wah", { {kVolume, 3.0f},  {kFiltOn, 1}, {kFiltModel, 0}, {kFiltFreq, 300}, {kFiltQ, 75}, {kFiltSens, 70},
                           {kAmpModel, 1}, {kAmpDrive, 15}, {kDlyOn, 0} });
        prog("Fuzz Wall", { {kVolume, -5.0f},  {kDistOn, 1}, {kDistModel, 4}, {kDistDrive, 85}, {kDistMid, 3},
                            {kAmpModel, 5}, {kAmpDrive, 40}, {kAmpCab, 4}, {kDlyMix, 15} });
        prog("Talk Box Lead", { {kVolume, -5.5f},  {kFiltOn, 1}, {kFiltModel, 4}, {kFiltSens, 80}, {kFiltQ, 70},
                                {kDistOn, 1}, {kDistModel, 0}, {kDistDrive, 55}, {kOrder, 1},
                                {kAmpModel, 4}, {kAmpDrive, 35}, {kDlyModel, 0}, {kDlyDiv, 9}, {kDlyMix, 25} });
        prog("Reverse Dream", { {kVolume, -2.5f},  {kModOn, 1}, {kModModel, 3}, {kModSpeed, 0.6f}, {kModDepth, 60}, {kModMix, 50},
                                {kDlyModel, 5}, {kDlyDiv, 13}, {kDlyRepeats, 45}, {kDlyMix, 55},
                                {kAmpModel, 3}, {kAmpVerb, 40} });
        prog("Chip Crush", { {kVolume, -6.0f},  {kDistOn, 1}, {kDistModel, 7}, {kDistDrive, 60},
                             {kFiltOn, 1}, {kFiltModel, 3}, {kFiltSpeed, 4}, {kFiltFreq, 700}, {kFiltQ, 80},
                             {kAmpOn, 0}, {kDlyModel, 6}, {kDlyDiv, 4}, {kDlyRepeats, 40}, {kDlyMod, 60}, {kDlyMix, 30} });
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "Model 6";
        info.vendor       = "ECHOSCAPE";
        info.uniqueId     = MPC_FOURCC(kUid[0], kUid[1], kUid[2], kUid[3]);
        info.version      = 1000;
        info.isInstrument = false;
        info.numInputs    = 2;
        info.numOutputs   = 2;
        info.tailSamples  = 48000 * 8;   // delay repeats and reverb ring on after the input stops
        return info;
    }
    static constexpr char kUid[5] = "EDJX";

    float sr_ = 44100.0f;
    m6::DistPedal   dist_;
    m6::ModPedal    mod_;
    m6::FilterPedal filt_;
    m6::DelayPedal  dly_;
    m6::AmpModeler  amp_;
    m6::Smooth volS_, inS_, mixS_, onS_[5];
};

MPC_PLUGIN_ENTRY(Model6)
