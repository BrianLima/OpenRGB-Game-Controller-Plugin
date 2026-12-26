#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

struct Rgb
{
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; }
    bool operator!=(const Rgb& o) const { return !(*this == o); }
};
using Colours = std::vector<Rgb>;

inline Rgb Mix(Rgb from, Rgb to, double share)
{
    share = std::clamp(share, 0.0, 1.0);
    auto one = [share](int a, int b) { return (uint8_t)(a + (b - a) * share + 0.5); };
    return { one(from.r, to.r), one(from.g, to.g), one(from.b, to.b) };
}

/// Hue in turns: 0 red, 1/3 green, 2/3 blue.
inline Rgb Hue(double turns)
{
    double h = (turns - (long long)turns) * 6;
    if(h < 0) h += 6;
    auto one = [h](double shift) { double d = h + shift; if(d >= 6) d -= 6; double v = d < 1 ? d : d < 3 ? 1 : d < 4 ? 4 - d : 0; return (uint8_t)(v * 255 + 0.5); };
    return { one(2), one(0), one(4) };
}

inline std::string ToHex(Rgb c) { char s[8]; std::snprintf(s, sizeof s, "#%02X%02X%02X", c.r, c.g, c.b); return s; }

inline bool FromHex(const std::string& s, Rgb& c)
{
    if(s.size() != 7 || s[0] != '#' || s.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) return false;
    unsigned long v = std::stoul(s.substr(1), nullptr, 16);
    c = { (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
    return true;
}
