// preset_probe: loads a VST2 .so, renders every program on a test loop at 120 BPM, prints peak / RMS against the dry
// loop, and writes each program's state chunk to <outdir>/<index>.bin (for the MPC .xpl presets).
//   preset_probe plugin.so outdir [sr]
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "mpc_vst2_abi.h"

static VstTimeInfo ti;
static double gSR = 44100.0, gPos = 0.0;

static VstIntPtr host(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterGetTime)
    {
        std::memset(&ti, 0, sizeof ti);
        ti.samplePos = gPos; ti.sampleRate = gSR; ti.tempo = 120.0; ti.ppqPos = gPos / gSR * 2.0;
        ti.timeSigNumerator = 4; ti.timeSigDenominator = 4;
        ti.flags = kVstTransportPlaying | kVstTempoValid | kVstPpqPosValid;
        return (VstIntPtr)&ti;
    }
    return 0;
}

// a test loop: plucky saw stabs on 8ths for 2 bars, then silence (so the echoes are measured too)
static void testLoop(std::vector<float>& L, std::vector<float>& R, double sr, double sec)
{
    const int n = (int)(sr * sec);
    L.assign(n, 0.0f); R.assign(n, 0.0f);
    const double eighth = sr * 0.25;
    const double notes[8] = { 220, 277.18, 329.63, 440, 329.63, 277.18, 246.94, 293.66 };
    for (int k = 0; k < 16; ++k)
    {
        int start = (int)(k * eighth);
        double f = notes[k % 8];
        for (int i = 0; i < (int)(sr * 0.12) && start + i < n; ++i)
        {
            double t = i / sr, ph = std::fmod(f * t, 1.0);
            float v = (float)((2.0 * ph - 1.0) * std::exp(-t * 30.0) * 0.5);
            L[start + i] += v; R[start + i] += v;
        }
    }
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::fprintf(stderr, "usage: preset_probe plugin.so outdir [sr]\n"); return 1; }
    if (argc > 3) gSR = std::atof(argv[3]);
    void* h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { std::fprintf(stderr, "%s\n", dlerror()); return 1; }
    auto entry = (AEffect * (*)(audioMasterCallback)) dlsym(h, "VSTPluginMain");
    AEffect* e = entry(host);
    auto D = [&](VstInt32 op, VstInt32 idx, VstIntPtr val, void* ptr, float opt) { return e->dispatcher(e, op, idx, val, ptr, opt); };
    D(effOpen, 0, 0, nullptr, 0);
    D(effSetSampleRate, 0, 0, nullptr, (float)gSR);
    D(effSetBlockSize, 0, 128, nullptr, 0);
    std::vector<float> inL, inR;
    testLoop(inL, inR, gSR, 6.0);
    double dryPk = 0, dryE = 0;
    for (size_t i = 0; i < inL.size(); ++i) { dryPk = std::fmax(dryPk, std::fabs(inL[i])); dryE += inL[i] * inL[i]; }
    const double dryRms = std::sqrt(dryE / inL.size());
    std::printf("dry: peak %.1f dBFS, rms %.1f dBFS\n", 20 * std::log10(dryPk), 20 * std::log10(dryRms));
    for (int p = 0; p < e->numPrograms; ++p)
    {
        char name[64] = {};
        D(effGetProgramNameIndexed, p, 0, name, 0);
        D(effSetProgram, 0, p, nullptr, 0);
        D(effMainsChanged, 0, 1, nullptr, 0);
        std::vector<float> oL(inL.size()), oR(inL.size()), bL(128), bR(128);
        gPos = 0;
        double pk = 0, en = 0, tailE = 0;
        bool bad = false;
        for (size_t i = 0; i < inL.size(); i += 128)
        {
            int n = (int)std::min<size_t>(128, inL.size() - i);
            std::memcpy(bL.data(), &inL[i], n * 4); std::memcpy(bR.data(), &inR[i], n * 4);
            float* ins[2] = { bL.data(), bR.data() };
            float* outs[2] = { bL.data(), bR.data() };
            e->processReplacing(e, ins, outs, n);
            for (int j = 0; j < n; ++j)
            {
                float a = bL[j], b = bR[j];
                if (!std::isfinite(a) || !std::isfinite(b)) bad = true;
                pk = std::fmax(pk, std::fmax(std::fabs(a), std::fabs(b)));
                en += 0.5 * (a * a + b * b);
                if (i + j > (size_t)(gSR * 4.2)) tailE += 0.5 * (a * a + b * b);
            }
            gPos += n;
        }
        D(effMainsChanged, 0, 0, nullptr, 0);
        double rms = std::sqrt(en / inL.size());
        void* chunk = nullptr;
        VstIntPtr sz = D(effGetChunk, 1, 0, &chunk, 0);
        std::string fn = std::string(argv[2]) + "/" + std::to_string(p) + ".bin";
        if (FILE* f = std::fopen(fn.c_str(), "wb")) { std::fwrite(chunk, 1, (size_t)sz, f); std::fclose(f); }
        std::printf("%2d %-22s peak %6.1f dBFS  rms %+5.1f dB vs dry  tail %6.1f dB  chunk %ld%s\n", p, name,
                    20 * std::log10(pk + 1e-12), 20 * std::log10(rms / dryRms), 10 * std::log10(tailE / inL.size() + 1e-20),
                    (long)sz, bad ? "  NaN!" : "");
    }
    D(effClose, 0, 0, nullptr, 0);
    return 0;
}
