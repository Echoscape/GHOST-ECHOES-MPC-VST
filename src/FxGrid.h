// FxGrid.h - shared engine for the ECHOSCAPE "pick an effect, set the mix" plugins.
// SPDX-License-Identifier: MIT
//
// Parameters (same order in every grid plugin, so skins and Q-Links line up):
//   0  Output      dB (harmless when the host nudges parameter 0)
//   1  Effect      which of the 16 effects is picked (Single mode) / whose knob the big dial edits (Link)
//   2  Mode        Single: only the picked effect runs, at Mix.  Link: every effect whose own
//                  amount is above 0 runs, chained in grid order (1 -> 16), each at its own amount.
//   3  Mix         amount of the picked effect in Single mode
//   4..19          per-effect amounts used in Link mode (named after the effect)
//   20+            plugin-specific extras (e.g. delay Speed / Feedback)
//
// Effects get a per-sample, smoothed amount a[i] in 0..1 and must sound dry at a == 0. Effects with
// tails (reverb, delay) keep running after their amount reaches 0 until fxTail() seconds pass, so
// tails ring out instead of being cut.
#pragma once

#include "mpc_plugin.h"
#include "FxKit.h"

class FxGrid : public mpc::Plugin
{
public:
    static constexpr int kNumFx = 16, kChunk = 64;
    enum { pOutput = 0, pEffect, pMode, pMix, pAmt0, kNumBase = pAmt0 + kNumFx };

    FxGrid(const mpc::PluginInfo& info, const char* const* names, float defaultMix = 50.0f) : mpc::Plugin(info)
    {
        using namespace mpc;
        std::vector<std::string> fx; for (int i = 0; i < kNumFx; ++i) fx.push_back(names[i]);
        addParam(floatParam("output", "Output", -24.0f, 12.0f, 0.0f, "dB", 1));
        addParam(choiceParam("effect", "Effect", fx, 0));
        addParam(choiceParam("mode", "Mode", { "Single", "Link" }, 0));
        addParam(floatParam("mix", "Mix", 0.0f, 100.0f, defaultMix, "%", 0));
        for (int i = 0; i < kNumFx; ++i)
        {
            ids_[i] = "amt" + std::to_string(i + 1);
            addParam(floatParam(ids_[i].c_str(), names[i], 0.0f, 100.0f, 0.0f, "%", 0));
        }
    }

    void prepare(double sampleRate, int) override
    {
        fx::kSR = (float)(sampleRate >= 8000.0 && sampleRate <= 384000.0 ? sampleRate : 44100.0);   // desktop hosts: 48 / 96 kHz
        rampStep_ = 1.0f / (0.025f * fx::kSR);
        outSmooth_ = 1.0f - std::exp(-1.0f / (0.02f * fx::kSR));
        fxPrepare();
    }

    void reset() override
    {
        for (int k = 0; k < kNumFx; ++k) { fxReset(k); cur_[k] = target(k); tail_[k] = 0; live_[k] = cur_[k] > 0.0f; }
        out_ = fx::dbToGain(get(pOutput));
        clock_ = 0.0;
        fxResetGlobal();
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const auto& tr = ctx.transport;
        bpm_ = (tr.tempoValid && tr.bpm > 1.0) ? tr.bpm : 120.0;
        bps_ = bpm_ / (60.0 * fx::kSR);
        spb_ = (float)(60.0 / bpm_ * fx::kSR);
        playing_ = tr.playing;
        const bool synced = tr.playing && tr.ppqValid;
        double beat = synced ? tr.ppqPos : clock_;
        fxBlockBegin();

        float tgt[kNumFx];
        for (int k = 0; k < kNumFx; ++k) tgt[k] = target(k);
        const float outT = fx::dbToGain(get(pOutput));

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* oL = ctx.outputs[0];
        float* oR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];

        for (int off = 0; off < ctx.numFrames; off += kChunk)
        {
            const int n = std::min(kChunk, ctx.numFrames - off);
            for (int i = 0; i < n; ++i) { L_[i] = inL[off + i]; R_[i] = inR[off + i]; }
            beat0_ = beat;

            for (int k = 0; k < kNumFx; ++k)
            {
                const float c0 = cur_[k], t = tgt[k];
                if (c0 == 0.0f && t == 0.0f)
                {
                    if (!live_[k]) continue;
                    if (tail_[k] <= 0) { fxReset(k); live_[k] = false; continue; }
                    tail_[k] -= n;
                    for (int i = 0; i < n; ++i) a_[i] = 0.0f;
                    fxRun(k, L_, R_, a_, n);
                    continue;
                }
                const float maxd = rampStep_ * (float)n;
                const float c1 = c0 + fx::clampf(t - c0, -maxd, maxd);
                const float inc = (c1 - c0) / (float)n;
                for (int i = 0; i < n; ++i) a_[i] = c0 + inc * (float)(i + 1);
                cur_[k] = c1;
                live_[k] = true;
                tail_[k] = (int)(fxTail(k) * fx::kSR);
                fxRun(k, L_, R_, a_, n);
            }

            for (int i = 0; i < n; ++i)
            {
                out_ += outSmooth_ * (outT - out_);
                oL[off + i] = safety(L_[i] * out_);
                oR[off + i] = safety(R_[i] * out_);
            }
            beat += bps_ * n;
        }
        if (!synced) clock_ = beat;
    }

protected:
    virtual void fxPrepare() = 0;
    virtual void fxReset(int k) = 0;
    virtual void fxRun(int k, float* L, float* R, const float* a, int n) = 0;
    virtual float fxTail(int) { return 0.05f; }      // seconds the effect keeps running at amount 0
    virtual void fxBlockBegin() {}
    virtual void fxResetGlobal() {}

    // beat position of sample i of the current chunk (quarter notes)
    double beatAt(int i) const { return beat0_ + bps_ * (double)i; }
    static float phaseOf(double beat, double lenBeats) { const double p = beat / lenBeats; return (float)(p - std::floor(p)); }

    static inline float safety(float y)
    {
        if (!std::isfinite(y)) return 0.0f;
        const float a = std::fabs(y);
        if (a <= 0.95f) return y;
        const float s = 0.95f + 0.05f * fx::fastTanh((a - 0.95f) * 20.0f);
        return y < 0.0f ? -s : s;
    }

    float target(int k) const
    {
        if (getInt(pMode) == 1) return get(pAmt0 + k) * 0.01f;
        return getInt(pEffect) == k ? get(pMix) * 0.01f : 0.0f;
    }

    double bpm_ = 120.0, bps_ = 120.0 / (60.0 * 44100.0), beat0_ = 0.0, clock_ = 0.0;
    float spb_ = 22050.0f;
    bool playing_ = false;

private:
    std::string ids_[kNumFx];
    float cur_[kNumFx] = {}, rampStep_ = 0.001f, out_ = 1.0f, outSmooth_ = 0.001f;
    int tail_[kNumFx] = {};
    bool live_[kNumFx] = {};
    float L_[kChunk], R_[kChunk], a_[kChunk];
};
