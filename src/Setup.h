#pragma once
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include <nlohmann/json.hpp>
#include "Colour.h"

/// How far each input of a controller is pressed, 0 to 1.
using Inputs = std::map<std::string, double>;

enum class PadKind { Other, Gamepad, Guitar, Drums };
enum class Action { Colour, Brightness };
enum class Behind { Off, Solid, Rainbow };

/// How a device is remembered. Its number in OpenRGB's list can change with every scan.
struct DeviceId
{
    std::string name, location;
    bool operator<(const DeviceId& o) const { return std::tie(name, location) < std::tie(o.name, o.location); }
    bool operator==(const DeviceId& o) const { return name == o.name && location == o.location; }
};
/// Which lights of which devices, by number and in order.
using Lights = std::map<DeviceId, std::vector<int>>;

struct ButtonLight
{
    static constexpr int MaxTransitionMs = 2000;
    std::string input;
    Lights lights;
    Action action = Action::Colour;
    Rgb colour{ 0, 180, 255 };
    int pressed = 100, released = 25, transition_ms = 150;
    nlohmann::json unknown;     // entries of newer versions, kept when saving
};

struct Background
{
    Behind kind = Behind::Off;
    Rgb colour{ 255, 255, 255 };
    int brightness = 40, speed = 30;
    nlohmann::json unknown;
};

struct ControllerSetup
{
    std::string name = "Controller";
    PadKind kind = PadKind::Other;
    std::vector<ButtonLight> buttons;   // at most one for each input
    Background background;
    static constexpr int MostGroups = 30;
    int groups = 6;                     // into how many a strip is divided while several colors are held; with 1 the newest takes it all
    nlohmann::json unknown;

    ButtonLight* Find(const std::string& input);
};

struct Settings
{
    static constexpr int Version = 1;
    bool on = true;
    std::string last;                   // the controller used last, of those with a setup
    std::map<std::string, ControllerSetup> controllers;
    nlohmann::json unknown;

    /// The controller whose background shows while none is connected: the one used last, or else the first one. Empty if there is none.
    std::string Resting() const;
};

/// Throws if the text is not a settings file at all. Single values that make no sense are replaced.
Settings FromJson(const std::string& text);
std::string ToJson(const Settings& s);

/// What people call an input: letters become fret and pad colors, and the numbers of other controllers "Button n".
std::string NameOf(PadKind kind, const std::string& input);
/// The color suggested for a new button.
Rgb ColourOf(const std::string& input);
/// Everything such a controller has, for choosing without pressing.
std::vector<std::string> InputsOf(PadKind kind);

/// Which present device each remembered one is: the same one if it is there, or else one of the same name that
/// nothing else claims, because a device that is plugged in elsewhere has another location.
std::map<DeviceId, DeviceId> Match(const Settings& s, const std::vector<DeviceId>& present);
/// The same lights under the names the devices have now. Those of missing devices stay as they are.
Lights Moved(const Lights& lights, const std::map<DeviceId, DeviceId>& match);

/// Some devices report names that are not valid text and could not be saved.
std::string CleanText(const std::string& s);
