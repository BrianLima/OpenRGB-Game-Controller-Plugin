#pragma once
#include <memory>
#include <thread>
#include "Devices.h"
#include "Pads.h"
#include "Pause.h"

/// What the tab shows.
struct EngineState
{
    std::vector<PadState> pads;
    std::string used;                   // the controller the lights follow
    PadSource::Pressed last_press;
    int devices_version = -1;
    std::vector<DeviceView> devices;
    int left_out = 0;
    std::vector<DeviceId> disturbed;
};

/// Connects controllers, setups and devices on a thread of its own.
class Engine
{
public:
    Engine(OpenRGBPluginAPIInterface* api, std::unique_ptr<PadSource> pads);
    ~Engine() { Stop(); }
    void Start();
    /// Gives all lights back and ends the thread. Takes at most about a second.
    void Stop();

    // Any thread:
    void Use(const Settings& s);
    /// Acts as if this button were held, until called with an empty input.
    void Test(const std::string& controller, const std::string& input);
    /// OpenRGB's announcement that its list of devices has changed or is about to.
    void ResourcesChanged(unsigned reason);
    EngineState State();

    // The thread's work, called directly by tests:
    /// One round. Returns how many milliseconds the next one can wait.
    double Step(double now);
    void Close() { closing = true; pause.Wake(); }
    bool Closed() const { return closing && !devices.AnyTaken(); }

    static constexpr double GoneMs = 3000;

private:
    void Follow(double now);

    std::unique_ptr<PadSource> pads;
    Pause pause;
    Devices devices;
    Picture picture;
    std::thread thread;
    std::atomic<bool> closing{false};

    std::mutex gate;
    Settings settings;
    std::string test_controller, test_input;
    EngineState state;
    int settings_version = 0;

    std::string current;                // the controller the lights follow
    double gone_since = -1;
    int presses_when_gone = 0;
    double last_step = -1;
    ControllerSetup setup;              // of the current one, with the names its devices have now
    std::string setup_of;
    bool setup_resting = false;         // it is not connected, and only its background shows
    int setup_settings = -1, setup_devices = -1;
    bool setup_on = false;
};
