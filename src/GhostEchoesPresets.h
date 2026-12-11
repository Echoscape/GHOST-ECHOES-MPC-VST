// Ghost Echoes factory presets (VST2 programs; the CLAP port and the MPC .xpl presets use the same list).
// Parameter order: 0 Output dB, 1 Effect, 2 Mode (0 Single / 1 Link), 3 Mix %, 4..19 per-effect amounts % (Link),
// 20 Speed (index into kSpeedNames), 21 Feedback %.
#pragma once
#include <initializer_list>
#include <utility>
#include <vector>

namespace ge_presets
{
enum Fx { Clean, PingPong, Tape, Lofi, Dark, Sweep, PitchUp, PitchDown, Reverse, Distort, Rota, Vibrato, Split, Ducked, Glitch, Ghost };
enum Sp { s32, s16T, s16, s8T, s16D, s8, s4T, s8D, s4, s2T, s4D, s2 };

struct Preset
{
    const char* name;
    std::vector<float> values;
};

// One effect at Mix (its Link amount set to the same, so switching to Link keeps the sound).
inline Preset single(const char* name, Fx fx, float mix, Sp speed, float feedback, float outDb = 0.0f)
{
    std::vector<float> v(22, 0.0f);
    v[0] = outDb; v[1] = (float)fx; v[2] = 0; v[3] = mix; v[4 + fx] = mix; v[20] = (float)speed; v[21] = feedback;
    return { name, v };
}

// A Link chain: every listed effect runs at its amount, in tile order.
inline Preset chain(const char* name, std::initializer_list<std::pair<Fx, float>> fx, Sp speed, float feedback, float outDb = 0.0f)
{
    std::vector<float> v(22, 0.0f);
    v[0] = outDb; v[2] = 1; v[3] = 50; v[20] = (float)speed; v[21] = feedback;
    bool first = true;
    for (auto& f : fx)
    {
        v[4 + f.first] = f.second;
        if (first) { v[1] = (float)f.first; first = false; }
    }
    return { name, v };
}

inline std::vector<Preset> all()
{
    return {
        // ---- the defaults first: program 0 is what a fresh instance sounds like
        single("Init", Clean, 50, s8D, 45),
        // ---- single effects
        single("Clean Dotted Eighth", Clean, 35, s8D, 35),
        single("Wide Ping Pong", PingPong, 40, s8, 50),
        single("Triplet Bounce", PingPong, 35, s8T, 45),
        single("Cassette Slap", Tape, 30, s16, 20),
        single("Worn Tape Echo", Tape, 45, s4, 60),
        single("Lofi Phone Echo", Lofi, 40, s8D, 50),
        single("Underwater Tail", Dark, 45, s4D, 65),
        single("Sweep Throw", Sweep, 50, s8, 70),
        single("Fifth Climb", PitchUp, 35, s8, 55),
        single("Octave Dive", PitchDown, 35, s4, 50),
        single("Backwards Vox", Reverse, 45, s4, 40),
        single("Dirty Repeats", Distort, 35, s16D, 55),
        single("Spinning Echo", Rota, 40, s8D, 55),
        single("Seasick Tape", Vibrato, 40, s8, 50),
        single("Split Dotted", Split, 40, s8, 45),
        single("Vocal Duck", Ducked, 45, s4, 50),
        single("Glitch Stutter", Glitch, 50, s16, 60),
        single("Ghost Wash", Ghost, 50, s4, 70),
        single("Ghost Choir", Ghost, 70, s2, 85),
        // ---- Link chains
        chain("Hyperpop Vox Throw", { { PingPong, 45 }, { PitchUp, 25 }, { Glitch, 20 } }, s16, 55),
        chain("Slushwave Haze", { { Tape, 40 }, { Dark, 35 }, { Vibrato, 30 }, { Ghost, 45 } }, s4, 70, -2.0f),
        chain("PlugnB Float", { { PingPong, 35 }, { Dark, 30 }, { Ghost, 30 } }, s8D, 55),
        chain("Future R&B Silk", { { Clean, 30 }, { Split, 25 }, { Ducked, 40 }, { Ghost, 20 } }, s8D, 45),
        chain("K-pop Hook Echo", { { PingPong, 40 }, { Split, 20 }, { Ducked, 45 } }, s8, 40),
        chain("Mall Memories", { { Tape, 35 }, { Lofi, 30 }, { Vibrato, 35 }, { Ghost, 40 } }, s4T, 60),
        chain("Chiptune Arp Echo", { { Lofi, 35 }, { PitchUp, 30 }, { Glitch, 25 } }, s16, 50),
        chain("8-Bit Dungeon", { { Lofi, 45 }, { PitchDown, 20 }, { Distort, 25 } }, s8T, 55),
        chain("Reverse Swell", { { Dark, 25 }, { Reverse, 45 }, { Ghost, 40 } }, s4, 60),
        chain("Broken VHS", { { Tape, 40 }, { Rota, 30 }, { Glitch, 35 } }, s16D, 55),
        chain("Digicore Shatter", { { PingPong, 30 }, { PitchUp, 25 }, { Distort, 35 }, { Glitch, 45 } }, s32, 50),
        chain("Dream Cascade", { { PingPong, 35 }, { PitchUp, 25 }, { Vibrato, 20 }, { Ghost, 45 } }, s4D, 75),
        chain("Pad Smear", { { Dark, 30 }, { Rota, 35 }, { Ghost, 55 } }, s2T, 80, -2.0f),
    };
}
}  // namespace ge_presets
