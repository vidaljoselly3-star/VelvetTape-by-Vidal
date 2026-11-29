#pragma once

#include <array>

namespace vt
{
struct Preset
{
    const char* name;
    float drive;     // 0..10
    float bias;      // -50..+50 %
    float wow;       // 0..100 %
    float low;       // -6..+6 dB
    float high;      // -6..+6 dB
    float mix;       // 0..100 %
    int   speed;     // 0 = 15 IPS, 1 = 30 IPS
    int   headroom;  // 0 = +4 dB, 1 = +6 dB, 2 = +9 dB
    bool  hq;
    bool  autocal;
};

inline const std::array<Preset, 5>& getPresets()
{
    static const std::array<Preset, 5> presets {{
        //  name                      drive  bias  wow   low   high  mix    spd head  hq     autocal
        { "Default 15 IPS",           3.5f,   0.f, 12.f,  0.0f,  0.0f, 100.f, 0,  1,  false, true },
        { "Mastering 30 IPS",         2.8f,   5.f,  3.f,  0.0f,  0.6f, 100.f, 1,  2,  true,  true },
        { "Warm Bus Glue",            5.0f,   0.f,  8.f,  0.6f, -0.5f,  70.f, 0,  1,  false, true },
        { "Tropical Punch (15 IPS)",  6.5f, -20.f, 18.f,  2.0f,  1.5f,  85.f, 0,  0,  false, true },
        { "Vintage Grit",             7.8f, -40.f, 45.f,  1.2f, -3.0f, 100.f, 0,  0,  false, true }
    }};
    return presets;
}
} // namespace vt
