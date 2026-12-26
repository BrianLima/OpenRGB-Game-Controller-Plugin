#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "Setup.h"

struct PadState { std::string id, name; PadKind kind = PadKind::Other; Inputs inputs; };

/// Whether a controller is being played, judged by presses rather than by what is on: some have switches that stay on.
class PadUse
{
public:
    /// Times are in milliseconds.
    void Update(const Inputs& inputs, double now);
    /// The latest reading was the same as the one before.
    void Unchanged() { rose.clear(); }
    /// What went from released to pressed in the latest reading, or nothing.
    const std::string& Rose() const { return rose; }
    /// The one to follow: the one in use until another is pressed while it is idle, or the first one if there is none.
    static PadUse* Choose(const std::vector<PadUse*>& all, PadUse* used, double now);

private:
    static constexpr double StuckMs = 2000;
    Inputs before;
    std::string rose;
    double last_press = 0;
    bool active = false, any_reading = false, any_press = false;
};

/// Collects readings of a controller until the lights ask for them.
class PressMemory
{
public:
    void Add(const Inputs& inputs);
    void Clear() { strongest.clear(); latest.clear(); }
    /// The strongest each input has been since the last call, so that not even the shortest tap is missed.
    /// Without a new reading in between, what was held then is still held.
    Inputs Take();

private:
    Inputs strongest, latest;
};

/// One line in the list of controllers.
struct ControllerEntry
{
    std::string id, name;
    PadKind kind = PadKind::Other;
    bool connected = false, in_use = false;
    /// Connected ones first, then those with a setup that are not connected.
    static std::vector<ControllerEntry> List(const std::vector<PadState>& connected, const std::string& used, const Settings& s);
};

/// The id an Xbox-style controller is saved under. Some report no product number (0), though Windows lists one.
/// Empty means it is not listed yet: ask again a little later, and the last time with settle.
std::string IdFor(int vendor, int product, int subtype, const std::vector<std::string>& listed, const std::vector<std::string>& taken, bool settle);

/// What XInput reports.
struct XReading
{
    unsigned short buttons = 0;
    unsigned char left_trigger = 0, right_trigger = 0;
    short left_x = 0, left_y = 0, right_x = 0, right_y = 0;
    bool operator==(const XReading& o) const { return std::tie(buttons, left_trigger, right_trigger, left_x, left_y, right_x, right_y) == std::tie(o.buttons, o.left_trigger, o.right_trigger, o.left_x, o.left_y, o.right_x, o.right_y); }
};
/// rests remembers where the whammy bar and tilt sensor of this controller rest, which differs between guitars.
Inputs FromXInput(PadKind kind, const XReading& r, Inputs& rests);

/// Direction pads count their positions clockwise from up; a value outside the range means released.
void SetHat(Inputs& d, long value, long min, long max);

/// Where the engine gets controllers from.
class PadSource
{
public:
    struct Pressed { int count = 0; std::string id, input; };
    virtual ~PadSource() = default;
    virtual std::vector<PadState> All() = 0;
    /// The controller used last, or the first one connected; an empty id when there is none.
    virtual PadState Used() = 0;
    /// Its presses since the last call.
    virtual Inputs Take() = 0;
    /// The newest press on any controller. The count goes up with each.
    virtual Pressed LastPress() = 0;
    /// Called from another thread whenever any of the above changes. Set once, before use.
    virtual void OnChange(std::function<void()> f) = 0;
};
