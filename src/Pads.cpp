#include "Pads.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

void PadUse::Update(const Inputs& inputs, double now)
{
    rose.clear();
    active = false;
    for(auto& i : inputs)
    {
        if(i.second <= 0.5 || i.first == "Tilt") continue; // a guitar standing upright is not being played
        active = true;
        auto was = before.find(i.first);
        if(any_reading && rose.empty() && (was == before.end() || was->second <= 0.5)) rose = i.first;
    }
    if(!rose.empty()) { last_press = now; any_press = true; }
    before = inputs;
    any_reading = true;
}

PadUse* PadUse::Choose(const std::vector<PadUse*>& all, PadUse* used, double now)
{
    if(std::find(all.begin(), all.end(), used) == all.end()) used = nullptr;
    auto pressed = std::find_if(all.begin(), all.end(), [used](PadUse* p) { return p != used && !p->rose.empty(); });
    if(!used) return pressed != all.end() ? *pressed : all.empty() ? nullptr : all.front();
    bool busy = used->active && used->any_press && now - used->last_press < StuckMs;
    return pressed != all.end() && !busy ? *pressed : used;
}

void PressMemory::Add(const Inputs& inputs)
{
    latest = inputs;
    for(auto& i : inputs) { double& s = strongest[i.first]; s = std::max(s, i.second); }
}

Inputs PressMemory::Take()
{
    Inputs result = strongest.empty() ? latest : strongest;
    strongest.clear();
    return result;
}

std::vector<ControllerEntry> ControllerEntry::List(const std::vector<PadState>& connected, const std::string& used, const Settings& s)
{
    std::vector<ControllerEntry> all;
    std::map<std::string, int> same;
    for(const PadState& p : connected) if(same[p.id]++ == 0) all.push_back({ p.id, p.name, p.kind, true, p.id == used });
    for(ControllerEntry& e : all) if(same[e.id] > 1) e.name += " (" + std::to_string(same[e.id]) + ")";

    std::vector<ControllerEntry> away;
    for(auto& c : s.controllers) if(!same.count(c.first)) away.push_back({ c.first, c.second.name, c.second.kind, false, false });
    auto lower = [](std::string t) { for(char& c : t) if(c >= 'A' && c <= 'Z') c += 'a' - 'A'; return t; };
    std::stable_sort(away.begin(), away.end(), [&](auto& a, auto& b) { return lower(a.name) < lower(b.name); });
    all.insert(all.end(), away.begin(), away.end());

    std::map<std::string, int> names;
    for(ControllerEntry& e : all) names[e.name]++;
    for(ControllerEntry& e : all)
    {
        if(names[e.name] < 2) continue;
        std::string number = e.id;
        for(auto& cut : { std::pair<const char*, const char*>{ "VID_", "" }, { "&PID_", ":" } }) { size_t at = number.find(cut.first); if(at != std::string::npos) number.replace(at, std::string(cut.first).size(), cut.second); }
        e.name += " " + number;
    }
    return all;
}

std::string IdFor(int vendor, int product, int subtype, const std::vector<std::string>& listed, const std::vector<std::string>& taken, bool settle)
{
    char prefix[20], full[24];
    std::snprintf(prefix, sizeof prefix, "VID_%04X&PID_", vendor & 0xFFFF);
    std::snprintf(full, sizeof full, "%s%04X", prefix, product & 0xFFFF);
    if(product != 0) return full;
    std::vector<std::string> others = taken;
    for(const std::string& id : listed)
    {
        if(id.compare(0, std::string(prefix).size(), prefix) != 0) continue;
        auto t = std::find(others.begin(), others.end(), id);
        if(t == others.end()) return id;
        others.erase(t); // two of the same kind: the second one may take the second entry
    }
    return settle || vendor == 0 ? "XINPUT_" + std::to_string(subtype) : "";
}

static double DeadZone(double v) { return std::clamp((v - 0.2) / 0.8, 0.0, 1.0); }

Inputs FromXInput(PadKind kind, const XReading& r, Inputs& rests)
{
    static const char* const names[16] = { "Up", "Down", "Left", "Right", "Start", "Back", "LS", "RS", "LB", "RB", nullptr, nullptr, "A", "B", "X", "Y" };
    Inputs d;
    for(int i = 0; i < 16; i++) if(names[i]) d[names[i]] = (r.buttons >> i) & 1;
    // Whammy bars and tilt sensors rest at different values on different guitars, so the lowest value seen counts as rest.
    auto from_rest = [&](const char* axis, double v)
    {
        double& rest = rests.emplace(axis, v).first->second;
        rest = std::min(rest, v);
        d[axis] = rest > 0.9 ? 0 : DeadZone((v - rest) / (1 - rest));
    };
    auto stick = [&](const std::string& axis, double v) { d[axis + "+"] = DeadZone(v); d[axis + "-"] = DeadZone(-v); };
    if(kind == PadKind::Guitar)
    {
        from_rest("Whammy", r.right_x / 32767.0);
        from_rest("Tilt", r.right_y / 32767.0);
    }
    else if(kind == PadKind::Gamepad)
    {
        d["LT"] = r.left_trigger / 255.0; d["RT"] = r.right_trigger / 255.0;
        stick("LX", r.left_x / 32767.0); stick("LY", r.left_y / 32767.0); stick("RX", r.right_x / 32767.0); stick("RY", r.right_y / 32767.0);
    }
    return d;
}

void SetHat(Inputs& d, long value, long min, long max)
{
    bool held = max > min && value >= min && value <= max;
    double angle = held ? 2 * 3.14159265358979 * (value - min) / (max - min + 1) : 0;
    d["Up"] = held && std::cos(angle) > 0.5; d["Down"] = held && std::cos(angle) < -0.5;
    d["Right"] = held && std::sin(angle) > 0.5; d["Left"] = held && std::sin(angle) < -0.5;
}
