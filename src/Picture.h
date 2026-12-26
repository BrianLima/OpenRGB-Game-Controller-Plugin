#pragma once
#include "Setup.h"

/// Where the lights of a device are, from 0 (left) to 1 (right).
/// part: which strip of the device each light belongs to; without it, all of them are one strip.
struct DeviceLayout { DeviceId id; std::vector<double> x; std::vector<int> part; };
struct Frame { Colours colours; bool urgent = false; /* shows a new press */ };

/// Works out the color of every light from the background, the setup and the pressed buttons.
class Picture
{
public:
    /// Call regularly with the seconds since the last call. Only devices the setup has a light on get a picture.
    /// While resting there is no controller, and the background shows as it is set, without what brightness buttons do to it.
    std::map<DeviceId, Frame> Step(const ControllerSetup& setup, const std::vector<DeviceLayout>& devices, const Inputs& inputs, double elapsed, bool resting = false);

    /// The next picture will differ even if nothing is pressed.
    bool Moving() const { return moving; }

    static constexpr double FadeSeconds = 0.12;     // short enough for fast notes, long enough to see a brief tap
    static constexpr double RestSeconds = 0.5;      // from the brightness of the released buttons to that of the background and back
    static constexpr double Press = 0.3;            // how much further than a moment ago counts as a new press

private:
    struct Button
    {
        double held = 0;            // at the last call
        double level = 0;           // how much of it shows
        double goal = 0;            // brightness: how far it still has to go before it may return
        unsigned long long turn = 0;// which one was pressed last
        bool past = false;          // released before the newest press, so it only fades out below the others
    };
    /// What a light in this group shows of the buttons on it, which come with the newest last. Those not fully pressed let the others through.
    Rgb Share(Rgb below, std::vector<const ButtonLight*> on, int groups, int group) const;

    std::map<std::string, Button> buttons;
    unsigned long long turns = 0;
    double phase = 0;
    double rest = 0;                // how far the brightness buttons have let go of the background
    bool moving = false;
};
