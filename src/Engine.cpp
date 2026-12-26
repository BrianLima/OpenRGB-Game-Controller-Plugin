#include "Engine.h"
#include "ResourceManagerCallback.h"
#include <algorithm>

Engine::Engine(OpenRGBPluginAPIInterface* api, std::unique_ptr<PadSource> source) : pads(std::move(source)), devices(api, [this] { pause.Wake(); })
{
    pads->OnChange([this] { pause.Wake(); });
}

void Engine::Start()
{
    thread = std::thread([this]
    {
        double closing_since = -1;
        while(true)
        {
            double now = Pause::Now(), wait = Step(now);
            if(closing && closing_since < 0) closing_since = now;
            if(Closed() || (closing && now - closing_since > 1000)) break;
            pause.Wait(wait);
        }
    });
}

void Engine::Stop()
{
    if(thread.joinable()) { Close(); thread.join(); }
    devices.Release(false);
}

void Engine::Use(const Settings& s)
{
    { std::lock_guard<std::mutex> lock(gate); settings = s; settings_version++; }
    pause.Wake();
}

void Engine::Test(const std::string& controller, const std::string& input)
{
    { std::lock_guard<std::mutex> lock(gate); test_controller = controller; test_input = input; }
    pause.Wake();
}

void Engine::ResourcesChanged(unsigned reason)
{
    // OpenRGB deletes old entries right after announcing a new list, so they must be let go of before this returns.
    if(reason == RESOURCEMANAGER_UPDATE_REASON_DETECTION_STARTED) devices.Release(true);
    else if(reason == RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED) devices.Release(false);
    else if(reason == RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE) devices.ScanEnded();
}

EngineState Engine::State()
{
    std::lock_guard<std::mutex> lock(gate);
    return state;
}

double Engine::Step(double now)
{
    double elapsed = last_step < 0 ? 0 : (now - last_step) / 1000;
    last_step = now;
    devices.Update(now);

    // Which controller the lights follow.
    std::vector<PadState> all = pads->All();
    PadState used = pads->Used();
    PadSource::Pressed last = pads->LastPress();
    std::string tested, test;
    { std::lock_guard<std::mutex> lock(gate); if(!test_input.empty()) { tested = test_controller; test = test_input; } }
    if(!tested.empty()) { current = tested; gone_since = -1; }
    else if(used.id == current) gone_since = -1;
    else if(current.empty() || std::any_of(all.begin(), all.end(), [this](auto& p) { return p.id == current; })) { current = used.id; gone_since = -1; }
    else
    {
        // It is gone. Wireless ones drop out now and then, so wait a little, unless another one is played meanwhile.
        if(gone_since < 0) { gone_since = now; presses_when_gone = last.count; }
        if(now - gone_since >= GoneMs || (!used.id.empty() && last.id == used.id && last.count != presses_when_gone)) { current = used.id; gone_since = -1; }
    }
    Inputs inputs = pads->Take();
    const bool resting = all.empty() && current.empty();
    if(resting || used.id != current) inputs.clear();
    if(!test.empty()) inputs[test] = 1;

    {
        std::lock_guard<std::mutex> lock(gate);
        if(setup_settings != settings_version || setup_devices != devices.Version() || setup_of != current || setup_resting != resting)
        {
            setup_settings = settings_version; setup_devices = devices.Version(); setup_of = current; setup_resting = resting;
            auto s = settings.controllers.find(resting ? settings.Resting() : current);
            setup_on = settings.on && s != settings.controllers.end() && (!resting || s->second.background.kind != Behind::Off);
            setup = setup_on ? s->second : ControllerSetup();
            std::vector<DeviceId> present;
            for(auto& d : devices.Layouts()) present.push_back(d.id);
            auto match = Match(settings, present);
            for(ButtonLight& b : setup.buttons) b.lights = Moved(b.lights, match);
        }
    }
    std::map<DeviceId, Frame> frames;
    if(setup_on && !closing) frames = picture.Step(setup, devices.Layouts(), inputs, elapsed, resting);
    std::set<DeviceId> wanted;
    for(auto& f : frames) wanted.insert(f.first);
    devices.Follow(wanted, now);
    for(auto& f : frames) devices.Show(f.first, f.second);
    devices.Send(now);

    {
        std::lock_guard<std::mutex> lock(gate);
        state.pads = std::move(all);
        state.used = current;
        state.last_press = last;
        state.left_out = devices.LeftOut();
        state.disturbed = devices.Disturbed();
        if(state.devices_version != devices.Version()) { state.devices_version = devices.Version(); state.devices = devices.Views(); }
    }
    if(devices.Busy() || (!frames.empty() && picture.Moving())) return 4;
    return devices.AnyTaken() ? 50 : 100; // a press ends the wait
}
