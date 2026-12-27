#pragma once
#include <cmath>

// Single source of truth for every parameter: DSP, host automation, GUI and presets.
enum ParamID {
    kInput, kHpf, kGate, kMud, kMudFreq, kHarsh, kDeess, kDeessFreq,
    kCompThresh, kCompRatio, kLeveler, kMakeup, kWarmth,
    kBody, kPresence, kAir,
    kDouble, kDelayMix, kDelayTime, kDelayFb, kRevMix, kRevDecay, kRevPre, kRevTone,
    kLoud, kCeiling, kOutput, kBypass,
    kNumParams,
    // read-only meters (processor -> GUI)
    kMeterComp = 100, kMeterLimit, kMeterOut
};

struct ParamInfo { const char* name; const char* unit; double min, max, def; bool isLog; };

inline const ParamInfo kInfo[kNumParams] = {
    {"Input",       "dB",  -24, 24,   0, false},
    {"Low Cut",     "Hz",   20, 300,  90, true},
    {"Gate",        "dB",  -80, -20, -80, false},   // -80 = off
    {"Mud Cut",     "dB",  -12, 3,   -2.5, false},
    {"Mud Freq",    "Hz",  150, 700, 320, true},
    {"Harshness",   "dB",  -12, 3,   -2, false},
    {"De-Ess",      "%",     0, 100,  40, false},
    {"Ess Freq",    "Hz", 3500, 10000, 6500, true},
    {"Threshold",   "dB",  -48, 0,   -20, false},
    {"Ratio",       ":1",    1, 10,    3, true},
    {"Leveler",     "%",     0, 100,  35, false},
    {"Makeup",      "dB",    0, 18,    3, false},
    {"Warmth",      "%",     0, 100,  25, false},
    {"Body",        "dB",   -9, 9,   1.5, false},
    {"Presence",    "dB",   -9, 9,     1, false},
    {"Air",         "dB",   -9, 9,     2, false},
    {"Doubler",     "%",     0, 100,  12, false},
    {"Delay Mix",   "%",     0, 100,   8, false},
    {"Delay Time",  "ms",   60, 800, 375, true},
    {"Feedback",    "%",     0, 80,   25, false},
    {"Reverb Mix",  "%",     0, 100,  18, false},
    {"Decay",       "s",   0.3, 6,   1.8, true},
    {"Pre-Delay",   "ms",    0, 150,  35, false},
    {"Reverb Tone", "Hz", 2000, 12000, 6000, true},
    {"Loudness",    "dB",    0, 18,    0, false},
    {"Ceiling",     "dB",  -12, 0,    -1, false},
    {"Output",      "dB",  -24, 12,    0, false},
    {"Bypass",      "",      0, 1,     0, false},
};

inline double toPlain(int id, double n) {
    const auto& p = kInfo[id];
    n = n < 0 ? 0 : n > 1 ? 1 : n;
    return p.isLog ? p.min * std::pow(p.max / p.min, n) : p.min + n * (p.max - p.min);
}
inline double toNorm(int id, double v) {
    const auto& p = kInfo[id];
    double n = p.isLog ? std::log(v / p.min) / std::log(p.max / p.min) : (v - p.min) / (p.max - p.min);
    return n < 0 ? 0 : n > 1 ? 1 : n;
}
