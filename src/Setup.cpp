#include "Setup.h"
#include <algorithm>
#include <cmath>
#include <set>
using nlohmann::json;

namespace
{
const char* const Kinds[] = { "other", "gamepad", "guitar", "drums" };
const char* const Actions[] = { "color", "brightness" };
const char* const Behinds[] = { "off", "solid", "rainbow" };

template<size_t N> int Which(const char* const (&names)[N], const json& j, const char* key, int otherwise)
{
    auto i = j.find(key);
    if(i != j.end() && i->is_string()) for(size_t n = 0; n < N; n++) if(*i == names[n]) return (int)n;
    return otherwise;
}

int Number(const json& j, const char* key, int otherwise, int most)
{
    auto i = j.find(key);
    if(i == j.end() || !i->is_number() || !std::isfinite(i->get<double>())) return otherwise;
    return (int)std::clamp(i->get<double>(), 0.0, (double)most);
}

std::string Text(const json& j, const char* key, const std::string& otherwise = "")
{
    auto i = j.find(key);
    return i != j.end() && i->is_string() ? i->get<std::string>() : otherwise;
}

Rgb Colour(const json& j, const char* key, Rgb otherwise)
{
    Rgb c;
    return FromHex(Text(j, key), c) ? c : otherwise;
}

/// The list or object under this key, or an empty one.
json Part(const json& j, const char* key, json::value_t type)
{
    auto i = j.find(key);
    return i != j.end() && i->type() == type ? *i : json(type);
}

/// What is left once the known entries are taken out.
json Rest(json j, std::initializer_list<const char*> known)
{
    for(const char* k : known) j.erase(k);
    return j;
}
json With(const json& unknown) { return unknown.is_object() ? unknown : json::object(); }

ButtonLight ToButton(const json& j)
{
    ButtonLight b, fresh;
    b.input = Text(j, "input");
    b.action = (Action)Which(Actions, j, "action", 0);
    b.colour = Colour(j, "color", fresh.colour);
    b.pressed = Number(j, "pressed", fresh.pressed, 100);
    b.released = Number(j, "released", fresh.released, 100);
    b.transition_ms = Number(j, "transition_ms", fresh.transition_ms, ButtonLight::MaxTransitionMs);
    for(const json& d : Part(j, "lights", json::value_t::array))
    {
        std::string device = d.is_object() ? Text(d, "device") : "";
        if(device.empty()) continue;
        std::set<int> numbers;
        for(const json& n : Part(d, "lights", json::value_t::array)) if(n.is_number_integer() && n.get<long long>() >= 0 && n.get<long long>() < 100000) numbers.insert(n.get<int>());
        if(!numbers.empty()) b.lights[{ device, Text(d, "location") }] = { numbers.begin(), numbers.end() };
    }
    b.unknown = Rest(j, { "input", "action", "color", "pressed", "released", "transition_ms", "lights" });
    return b;
}

json ToJson(const ButtonLight& b)
{
    json j = With(b.unknown), lights = json::array();
    for(auto& d : b.lights) if(!d.second.empty()) lights.push_back({ { "device", d.first.name }, { "location", d.first.location }, { "lights", d.second } });
    j["input"] = b.input; j["action"] = Actions[(int)b.action]; j["color"] = ToHex(b.colour);
    j["pressed"] = b.pressed; j["released"] = b.released; j["transition_ms"] = b.transition_ms; j["lights"] = lights;
    return j;
}

ControllerSetup ToSetup(const json& j)
{
    ControllerSetup c;
    c.name = Text(j, "name", c.name);
    c.kind = (PadKind)Which(Kinds, j, "kind", 0);
    json g = Part(j, "background", json::value_t::object);
    c.background = { (Behind)Which(Behinds, g, "kind", 0), Colour(g, "color", c.background.colour), Number(g, "brightness", c.background.brightness, 100), Number(g, "speed", c.background.speed, 100), Rest(g, { "kind", "color", "brightness", "speed" }) };
    for(const json& b : Part(j, "buttons", json::value_t::array))
        if(b.is_object() && !Text(b, "input").empty() && !c.Find(Text(b, "input"))) c.buttons.push_back(ToButton(b));
    c.groups = std::max(1, Number(j, "groups", c.groups, ControllerSetup::MostGroups));
    c.unknown = Rest(j, { "name", "kind", "background", "groups", "buttons" });
    return c;
}

json ToJson(const ControllerSetup& c)
{
    json j = With(c.unknown), g = With(c.background.unknown), buttons = json::array();
    g["kind"] = Behinds[(int)c.background.kind]; g["color"] = ToHex(c.background.colour); g["brightness"] = c.background.brightness; g["speed"] = c.background.speed;
    for(auto& b : c.buttons) buttons.push_back(ToJson(b));
    j["name"] = c.name; j["kind"] = Kinds[(int)c.kind]; j["background"] = g; j["groups"] = c.groups; j["buttons"] = buttons;
    return j;
}

using Names = std::map<std::string, std::string>;
const Names GuitarNames{ { "A", "Green" }, { "B", "Red" }, { "Y", "Yellow" }, { "X", "Blue" }, { "LB", "Orange" }, { "Up", "Strum up" }, { "Down", "Strum down" }, { "Back", "Star power" } };
const Names DrumNames{ { "A", "Green" }, { "B", "Red" }, { "Y", "Yellow" }, { "X", "Blue" }, { "RB", "Orange" }, { "LB", "Kick pedal" } };
const Names PlainNames{ { "Up", "D-pad up" }, { "Down", "D-pad down" }, { "Left", "D-pad left" }, { "Right", "D-pad right" }, { "LS", "Left stick press" }, { "RS", "Right stick press" }, { "LT", "Left trigger" }, { "RT", "Right trigger" },
    { "LX-", "Left stick left" }, { "LX+", "Left stick right" }, { "LY-", "Left stick down" }, { "LY+", "Left stick up" }, { "RX-", "Right stick left" }, { "RX+", "Right stick right" }, { "RY-", "Right stick down" }, { "RY+", "Right stick up" } };
}

ButtonLight* ControllerSetup::Find(const std::string& input)
{
    for(ButtonLight& b : buttons) if(b.input == input) return &b;
    return nullptr;
}

std::string Settings::Resting() const
{
    return controllers.count(last) ? last : controllers.empty() ? "" : controllers.begin()->first;
}

Settings FromJson(const std::string& text)
{
    json j = json::parse(text);
    if(!j.is_object()) throw std::runtime_error("not a settings file");
    Settings s;
    auto on = j.find("on");
    if(on != j.end() && on->is_boolean()) s.on = *on;
    json controllers = Part(j, "controllers", json::value_t::object);
    for(auto& c : controllers.items()) if(c.value().is_object() && !c.key().empty()) s.controllers[c.key()] = ToSetup(c.value());
    s.last = Text(j, "last");
    s.unknown = Rest(j, { "version", "on", "last", "controllers" });
    return s;
}

std::string ToJson(const Settings& s)
{
    json j = With(s.unknown), controllers = json::object();
    for(auto& c : s.controllers) controllers[c.first] = ToJson(c.second);
    j["version"] = Settings::Version; j["on"] = s.on; j["controllers"] = controllers;
    if(!s.last.empty()) j["last"] = s.last;
    return j.dump(2, ' ', false, json::error_handler_t::replace);
}

std::string CleanText(const std::string& s)
{
    return json::parse(json(s).dump(-1, ' ', false, json::error_handler_t::replace)).get<std::string>();
}

std::string NameOf(PadKind kind, const std::string& input)
{
    for(const Names* names : { kind == PadKind::Guitar ? &GuitarNames : kind == PadKind::Drums ? &DrumNames : &PlainNames, &PlainNames })
    {
        auto n = names->find(input);
        if(n != names->end()) return n->second;
    }
    return !input.empty() && input.find_first_not_of("0123456789") == std::string::npos ? "Button " + input : input;
}

Rgb ColourOf(const std::string& input)
{
    if(input == "A") return { 0, 255, 32 };
    if(input == "B") return { 255, 0, 0 };
    if(input == "Y") return { 255, 200, 0 };
    if(input == "X") return { 0, 80, 255 };
    if(input == "LB" || input == "RB") return { 255, 80, 0 };
    return ButtonLight().colour;
}

std::vector<std::string> InputsOf(PadKind kind)
{
    if(kind == PadKind::Guitar) return { "A", "B", "Y", "X", "LB", "Up", "Down", "Whammy", "Tilt", "Back", "Start", "Left", "Right", "RB", "LS", "RS" };
    if(kind == PadKind::Drums) return { "B", "Y", "X", "RB", "A", "LB", "Back", "Start", "Up", "Down", "Left", "Right", "LS", "RS" };
    std::vector<std::string> all{ "Up", "Down", "Left", "Right" };
    if(kind == PadKind::Gamepad) return { "A", "B", "X", "Y", "LB", "RB", "LT", "RT", "Up", "Down", "Left", "Right", "Back", "Start", "LS", "RS", "LX-", "LX+", "LY-", "LY+", "RX-", "RX+", "RY-", "RY+" };
    for(int i = 32; i > 0; i--) all.insert(all.begin(), std::to_string(i));
    return all;
}

std::map<DeviceId, DeviceId> Match(const Settings& s, const std::vector<DeviceId>& present)
{
    std::map<DeviceId, DeviceId> result;
    std::set<DeviceId> remembered, free(present.begin(), present.end());
    for(auto& c : s.controllers) for(auto& b : c.second.buttons) for(auto& l : b.lights) remembered.insert(l.first);
    for(const DeviceId& r : remembered) if(free.erase(r)) result[r] = r;
    for(const DeviceId& r : remembered)
    {
        if(result.count(r)) continue;
        // In the order OpenRGB lists them, so that several of the same kind stay in line.
        for(const DeviceId& p : present) if(p.name == r.name && free.erase(p)) { result[r] = p; break; }
    }
    return result;
}

Lights Moved(const Lights& lights, const std::map<DeviceId, DeviceId>& match)
{
    Lights result;
    for(auto& l : lights)
    {
        auto m = match.find(l.first);
        result[m == match.end() ? l.first : m->second] = l.second;
    }
    return result;
}
