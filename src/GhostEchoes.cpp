// Ghost Echoes - 16 tempo-synced delays, from clean to chaotic. By ECHOSCAPE.
// SPDX-License-Identifier: MIT
//
// Pick a delay, set Speed (note value) and Feedback, turn up the Mix. Echoes keep repeating
// after you switch effect or turn the mix down.
// Effects: Clean, Ping Pong, Tape, Lofi, Dark, Filter Sweep, Pitch Up, Pitch Down, Reverse,
//          Distort, Rota, Vibrato, Split, Ducked, Glitch, Ghost.
#include "FxGrid.h"
#include "GhostEchoesPresets.h"

using namespace fx;

namespace ghost {
const char* const kNames[16] = { "Clean", "Ping Pong", "Tape", "Lofi", "Dark", "Filter Sweep", "Pitch Up", "Pitch Down",
                                 "Reverse", "Distort", "Rota", "Vibrato", "Split", "Ducked", "Glitch", "Ghost" };
enum { kClean, kPing, kTape, kLofi, kDark, kSweep, kUp, kDown, kReverse, kDistort, kRota, kVibrato, kSplit, kDucked, kGlitch, kGhost };
const char* const kSpeedNames[12] = { "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2" };
const float kSpeedBeats[12] = { 0.125f, 0.16667f, 0.25f, 0.33333f, 0.375f, 0.5f, 0.66667f, 0.75f, 1.0f, 1.33333f, 1.5f, 2.0f };
constexpr float kMaxSec = 3.0f;

struct Slot
{
    Delay l, r; StereoBiquad f1, f2; StereoSvf svf; PitchShifter ps; Reverser rv; Decimator dec; EnvFollower env;
    Allpass apL[4], apR[4];
    float t = 0.0f;            // current (gliding) delay time in samples
    float fbL = 0.0f, fbR = 0.0f, g = 1.0f, ph = 0.0f;
    long gStep = -1; float gOff = 0.0f;
};
} // namespace ghost
using namespace ghost;

class GhostEchoes : public FxGrid
{
public:
    enum { pSpeed = kNumBase, pFeedback };
    static mpc::PluginInfo info()
    {
        mpc::PluginInfo i; i.name = "Ghost Echoes"; i.vendor = "ECHOSCAPE";
        i.uniqueId = MPC_FOURCC('E', 'M', 'N', 'J'); i.version = 1100; i.isInstrument = false;
        i.numInputs = 2; i.numOutputs = 2; i.tailSamples = (int)(kSR * 12);
        return i;
    }
    GhostEchoes() : FxGrid(info(), kNames)
    {
        std::vector<std::string> sp; for (auto* s : kSpeedNames) sp.push_back(s);
        addParam(mpc::choiceParam("speed", "Speed", sp, 7));
        addParam(mpc::floatParam("feedback", "Feedback", 0.0f, 100.0f, 45.0f, "%", 0));
        for (const auto& p : ge_presets::all()) addProgram(p.name, p.values);
    }

protected:
    void fxPrepare() override
    {
        const int n = (int)(kMaxSec * kSR) + 64;
        for (int k = 0; k < 16; ++k)
        {
            Slot& s = s_[k];
            s.l.prepare(n); s.r.prepare(n);
            if (k == kUp || k == kDown) s.ps.prepare(k == kUp ? 40.0f : 70.0f);
            if (k == kReverse) s.rv.prepare(n);
            if (k == kGhost) { static const int al[4] = { 142, 379, 107, 277 }; for (int j = 0; j < 4; ++j) { s.apL[j].prepare(al[j] * 3); s.apR[j].prepare(al[j] * 3 + 31); } }
        }
        for (int k = 0; k < 16; ++k) fxReset(k);
    }

    void fxReset(int k) override
    {
        Slot& s = s_[k];
        s.l.reset(); s.r.reset(); s.f1.reset(); s.f2.reset(); s.svf.reset(); s.dec.reset(); s.env.reset();
        if (k == kUp || k == kDown) s.ps.reset();
        if (k == kReverse) s.rv.reset();
        if (k == kGhost) for (int j = 0; j < 4; ++j) { s.apL[j].reset(); s.apR[j].reset(); }
        s.t = timeSamples(); s.fbL = s.fbR = 0.0f; s.g = 1.0f; s.gStep = -1; s.gOff = 0.0f;
        switch (k)
        {
        case kTape: s.f1.l.lowPass(5000.0f, 0.6f); s.f1.copy(); s.f2.l.highPass(90.0f); s.f2.copy(); break;
        case kLofi: s.f1.l.bandPass(1300.0f, 0.6f); s.f1.copy(); break;
        case kDark: s.f1.l.lowPass(1700.0f, 0.6f); s.f1.copy(); s.f2.l.highPass(160.0f); s.f2.copy(); break;
        case kUp: s.f1.l.lowPass(7000.0f, 0.6f); s.f1.copy(); s.f2.l.highPass(250.0f); s.f2.copy(); break;
        case kDown: s.f1.l.lowPass(4000.0f, 0.6f); s.f1.copy(); s.f2.l.highPass(70.0f); s.f2.copy(); break;
        case kDistort: s.f1.l.highPass(180.0f); s.f1.copy(); s.f2.l.lowPass(6000.0f); s.f2.copy(); break;
        case kDucked: s.env.setMs(5.0f, 220.0f); break;
        case kGhost: s.f1.l.lowPass(5500.0f, 0.6f); s.f1.copy(); break;
        default: s.f1.l.lowPass(12000.0f, 0.6f); s.f1.copy(); break;
        }
    }

    float fxTail(int k) override
    {
        const float fb = std::min(0.97f, feedback() * (k == kGhost ? 1.0f : 1.0f));
        const float rep = fb > 0.01f ? 60.0f / (-20.0f * std::log10(fb)) : 1.0f;
        float sec = (rep + 1.0f) * timeSamples() / kSR * (k == kSplit ? 1.5f : 1.0f) + (k == kReverse ? 2.0f * timeSamples() / kSR : 0.0f);
        return std::min(12.0f, sec + 0.2f);
    }

    void fxRun(int k, float* L, float* R, const float* a, int n) override
    {
        Slot& s = s_[k];
        const float want = timeSamples();
        float fb = feedback();
        if (k == kSweep)
        {
            const float p = phaseOf(beatAt(0), 8.0);
            s.svf.set(300.0f * fastExp2(3.7f * (0.5f + 0.5f * fastSin01(p))), 2.2f);
        }
        if (k == kReverse) s.rv.setLen((int)want);
        for (int i = 0; i < n; ++i)
        {
            const float x = L[i], y = R[i], am = a[i];
            s.t += 0.0006f * (want - s.t);      // glide on tempo / speed changes (tape-style)
            const float T = s.t;
            const float sendL = x * am, sendR = y * am;
            float dl, dr;   // delayed signals
            switch (k)
            {
            case kTape:
            {
                s.ph += 0.6f / kSR; if (s.ph >= 1.0f) s.ph -= 1.0f;
                const float m = 18.0f * fastSin01(s.ph) + 3.0f * fastSin01(s.ph * 9.0f);
                dl = s.l.tap(T + m); dr = s.r.tap(T + m + 7.0f); break;
            }
            case kVibrato:
            {
                s.ph += 5.0f / kSR; if (s.ph >= 1.0f) s.ph -= 1.0f;
                const float m = 160.0f * (1.0f + fastSin01(s.ph));
                dl = s.l.tap(T + m); dr = s.r.tap(T + 160.0f + 160.0f * fastSin01(s.ph + 0.25f)); break;
            }
            case kSplit: dl = s.l.tap(T); dr = s.r.tap(T * 1.5f); break;
            case kGlitch:
            {
                const long st = (long)std::floor(beatAt(i) * 4.0);
                if (st != s.gStep) { s.gStep = st; const float u = rng_.uni(); s.gOff = u < 0.5f ? 0.0f : std::floor(rng_.uni() * 4.0f) * T * 0.25f; }
                dl = s.l.tap(T + s.gOff); dr = s.r.tap(T + s.gOff * 0.5f); break;
            }
            default: dl = s.l.tap(T); dr = s.r.tap(T); break;
            }

            // loop processing (what each repeat goes through)
            float ll = dl, lr = dr;
            switch (k)
            {
            case kTape: ll = fastTanh(ll * 1.5f) * 0.72f; lr = fastTanh(lr * 1.5f) * 0.72f; s.f1.run(ll, lr); s.f2.run(ll, lr); break;
            case kLofi:
            {
                s.f1.run(ll, lr); ll = quantize(ll, 48.0f); lr = quantize(lr, 48.0f); s.dec.run(ll, lr, 3.0f); fb = std::min(fb * 1.15f, 0.95f); break;
            }
            case kDark: s.f1.run(ll, lr); s.f2.run(ll, lr); break;
            case kSweep: s.svf.l.run(ll); s.svf.r.run(lr); ll = s.svf.l.bp * s.svf.l.k * 1.15f; lr = s.svf.r.bp * s.svf.r.k * 1.15f; break;
            case kUp: case kDown:
            {
                float pl, pr; s.ps.run(ll, lr, k == kUp ? 1.4983f : 0.5f, pl, pr);   // up a fifth / down an octave per repeat
                s.f1.run(pl, pr); s.f2.run(pl, pr); ll = pl; lr = pr; break;
            }
            case kDistort: s.f1.run(ll, lr); ll = fastTanh(ll * 3.0f) * 0.5f; lr = fastTanh(lr * 3.0f) * 0.5f; s.f2.run(ll, lr); break;
            case kGhost:
                for (int j = 0; j < 4; ++j) { ll = s.apL[j].runTrue(ll, 0.6f); lr = s.apR[j].runTrue(lr, 0.6f); }
                s.f1.run(ll, lr); break;
            default: s.f1.run(ll, lr); break;
            }

            // write: feedback routing
            // the repeats pass a soft limiter, so even 100% feedback can't run away
            const float rl = loopSat(ll * fb), rr = loopSat(lr * fb);
            if (k == kPing || k == kSplit)
            {
                s.l.push(flushDenormal(0.5f * (sendL + sendR) + rr));
                s.r.push(flushDenormal(rl));
            }
            else
            {
                s.l.push(flushDenormal(sendL + rl));
                s.r.push(flushDenormal(sendR + rr));
            }

            // what we hear
            float wl = ll, wr = lr;
            switch (k)
            {
            case kReverse: s.rv.run(dl, dr, wl, wr); break;
            case kRota:
            {
                const float p = phaseOf(beatAt(i), 2.0);
                float gl, gr; panGains(fastSin01(p), gl, gr);
                const float m = 0.5f * (wl + wr); wl = m * gl * 1.4f; wr = m * gr * 1.4f; break;
            }
            case kDucked:
            {
                const float e = s.env.run(0.5f * (x + y));
                const float d = clampf(1.0f - e * 7.0f, 0.1f, 1.0f);
                s.g += 0.003f * (d - s.g); wl *= s.g * 1.3f; wr *= s.g * 1.3f; break;
            }
            default: break;
            }
            const float dry = 1.0f - 0.3f * am;
            L[i] = x * dry + wl * 0.85f;
            R[i] = y * dry + wr * 0.85f;
        }
    }

private:
    float timeSamples() const
    {
        const int sp = mpc::clamp(getInt(pSpeed), 0, 11);
        return clampf(kSpeedBeats[sp] * spb_, 32.0f, kMaxSec * kSR);
    }
    static inline float loopSat(float v)
    {
        const float a = std::fabs(v);
        if (a < 0.5f) return v;
        const float o = 0.5f + 0.4f * fastTanh((a - 0.5f) * 2.5f);
        return v < 0.0f ? -o : o;
    }
    float feedback() const { return get(pFeedback) * 0.0095f; }

    Slot s_[16];
    Rng rng_;
};

MPC_PLUGIN_ENTRY(GhostEchoes)
