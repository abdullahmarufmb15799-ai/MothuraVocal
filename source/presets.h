#pragma once
#include "params.h"
#include <utility>
#include <vector>

struct Preset { const char* name; std::vector<std::pair<int, double>> values; };

// Every preset starts from the defaults, then applies these overrides.
inline const std::vector<Preset>& presets() {
    static const std::vector<Preset> p = {
        {"Folk Warm", {}},
        {"Female Lead", {{kHpf,130},{kMud,-3},{kMudFreq,380},{kHarsh,-3},{kDeess,50},{kDeessFreq,7200},
                         {kBody,1},{kPresence,0.5},{kAir,2.5},{kRevMix,20},{kRevDecay,2.1}}},
        {"Male Lead",   {{kHpf,80},{kMud,-3},{kMudFreq,280},{kDeessFreq,5800},{kDeess,35},
                         {kBody,1},{kPresence,2},{kAir,2},{kWarmth,30},{kRevMix,15}}},
        {"Intimate",    {{kCompThresh,-24},{kCompRatio,2.5},{kLeveler,50},{kDouble,0},{kDelayMix,0},
                         {kRevMix,10},{kRevDecay,1.1},{kRevPre,20},{kBody,2.5}}},
        {"Big Chorus",  {{kCompThresh,-24},{kCompRatio,4},{kDouble,40},{kDelayMix,14},{kRevMix,28},
                         {kRevDecay,2.8},{kRevPre,50},{kPresence,2}}},
        {"Master Bus",  {{kHpf,25},{kMud,-1},{kHarsh,-0.5},{kDeess,0},{kCompThresh,-16},{kCompRatio,1.5},
                         {kLeveler,15},{kMakeup,1},{kWarmth,12},{kBody,0.5},{kPresence,0},{kAir,1},
                         {kDouble,0},{kDelayMix,0},{kRevMix,0},{kLoud,4},{kCeiling,-1}}},
    };
    return p;
}
