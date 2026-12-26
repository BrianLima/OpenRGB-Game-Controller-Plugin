#include "FakeOpenRGB.h"
#include <thread>

namespace
{
const std::string Guitar = "VID_1430&PID_2883", Xbox = "VID_045E&PID_028E";
const RGBColor Before = 0x090909, RedLight = 0x0000FF, Dark = 0;
using Shown = std::vector<RGBColor>;

/// OpenRGB with four devices, one guitar and an engine, all in pretend time.
struct World
{
    FakeOpenRGB rgb;
    Device ram, mouse, board, fan;
    FakePads* pads = new FakePads;
    Settings settings;
    Engine engine{ &rgb, std::unique_ptr<PadSource>(pads) };
    double now = 1000, next = 0;

    World()
    {
        ram = rgb.Add("RAM", "I2C: SMBus, address 0x71", 4, 25); mouse = rgb.Add("Mouse", "HID: port 1", 3, 17); board = rgb.Add("Board", "HID: port 2", 2, 20); fan = rgb.Add("Fan", "HID: port 3", 2, 20);
        pads->Connect(Guitar, "Guitar", PadKind::Guitar);
        ControllerSetup& g = settings.controllers[Guitar]; g.name = "Guitar"; g.kind = PadKind::Guitar;
        ButtonLight a; a.input = "A"; a.colour = { 255, 0, 0 }; a.lights = { { Id(ram), { 2 } } }; g.buttons.push_back(a);
        ButtonLight b; b.input = "B"; b.colour = { 255, 0, 0 }; b.lights = { { Id(mouse), { 0 } } }; g.buttons.push_back(b);
        engine.Use(settings);
    }
    static DeviceId Id(Device& d) { return { d->name, d->location }; }
    ControllerSetup& Setup() { return settings.controllers[Guitar]; }
    void Run(double ms) { for(double end = now + ms; now < end; now += 1) { if(now >= next) next = now + 4; else { rgb.Tick(now); continue; } engine.Step(now); rgb.Tick(now); } }
    void Press(std::string input, double value = 1) { pads->Set(Guitar, { { input, value } }); }
    void Refetch() { ram = Find("RAM"); mouse = Find("Mouse"); }
    Device Find(std::string name) { for(auto& d : rgb.list) if(d->name == name) return d; return nullptr; }
    static bool Untouched(Device d) { return d->updates == 0 && d->mode_changes == 0; }
    static bool Restored(Device d, int mode = 1, RGBColor c = Before) { return d->service_mode == mode && d->active == mode && d->service_colors == Shown(d->colors.size(), c); }
};
}

TEST(APressReachesOnlyTheDevicesOfTheSetup)
{
    World w; w.Run(500);
    EQUAL(0, w.ram->service_mode); CHECK((w.ram->shown == Shown{ 0, 0, 0, 0 }));
    w.Press("A"); w.Run(60);
    CHECK((w.ram->shown == Shown{ 0, 0, RedLight, 0 })); CHECK((w.mouse->shown == Shown{ 0, 0, 0 }));
    w.Press("A", 0); w.Run(250);
    CHECK((w.ram->shown == Shown{ 0, 0, 0, 0 }));
    CHECK(World::Untouched(w.board) && World::Untouched(w.fan));
}

TEST(NothingIsTouchedWithoutLightsInTheSetup)
{
    World w; w.settings = {}; w.engine.Use(w.settings); w.Run(500); w.Press("A"); w.Run(500);
    for(auto& d : w.rgb.list) CHECK(World::Untouched(d));
}

TEST(LightsAreGivenBackWhenSwitchedOff)
{
    World w; w.Setup().background.kind = Behind::Rainbow; w.engine.Use(w.settings); w.Run(1000); w.Press("A"); w.Run(200);
    w.settings.on = false; w.engine.Use(w.settings); w.Run(700);
    CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
    int updates = w.ram->updates; w.Run(1000); EQUAL(updates, w.ram->updates);
    w.settings.on = true; w.engine.Use(w.settings); w.Run(500);
    CHECK(w.ram->shown[2] == RedLight); // the button is still held
}

TEST(SwitchingOffAndOnQuicklyKeepsTheOriginalLighting)
{
    for(int ms = 0; ms < 260; ms += 3)
    {
        World w; w.Setup().background.kind = Behind::Rainbow; w.engine.Use(w.settings); w.Run(500);
        for(int i = 0; i < 4; i++) { w.settings.on = i % 2 != 0; w.engine.Use(w.settings); w.Run(ms + i); }
        w.Press("A"); w.Run(500); if(w.ram->shown[2] != RedLight) Tests::Fail(__FILE__, __LINE__, "dark after " + std::to_string(ms) + " ms");
        w.settings.on = false; w.engine.Use(w.settings); w.Run(700);
        if(!World::Restored(w.ram) || !World::Restored(w.mouse)) Tests::Fail(__FILE__, __LINE__, "not given back after " + std::to_string(ms) + " ms");
    }
}

TEST(AnEffectStartedMeanwhileDoesNotBringOurPictureBack)
{
    World w; w.Run(500); w.Press("A"); w.Run(200);
    w.ram->Put({ 1, {} }); w.Run(600); // only the mode changes; the colors the service has are ours
    w.settings.on = false; w.engine.Use(w.settings); w.Run(700); CHECK(World::Restored(w.ram));
}

TEST(OnlyTheRemovedDeviceIsGivenBack)
{
    World w; w.Run(500);
    w.Setup().buttons.pop_back(); w.engine.Use(w.settings); w.Run(500);
    CHECK(World::Restored(w.mouse)); EQUAL(0, w.ram->service_mode);
}

TEST(AShortDropoutChangesNothing)
{
    World w; w.Run(500); int modes = w.ram->mode_changes;
    w.pads->Disconnect(Guitar); w.Run(2500);
    EQUAL(0, w.ram->service_mode);
    w.pads->Connect(Guitar, "Guitar", PadKind::Guitar); w.Run(2000); w.Press("A"); w.Run(60);
    EQUAL(RedLight, w.ram->shown[2]); EQUAL(modes, w.ram->mode_changes);
}

TEST(LightsAreGivenBackThreeSecondsAfterTheControllerIsGone)
{
    World w; w.Run(500); w.Press("A"); w.Run(100);
    w.pads->Disconnect(Guitar); w.Run(300);
    EQUAL(Dark, w.ram->shown[2]); // not stuck
    w.Run(2500); EQUAL(0, w.ram->service_mode);
    w.Run(1000); CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
}

TEST(TheBackgroundStaysWithoutAController)
{
    World w; Background g; g.kind = Behind::Solid; g.colour = { 255, 255, 255 }; g.brightness = 40; w.Setup().background = g;
    ButtonLight up; up.input = "Up"; up.action = Action::Brightness; up.released = 50; up.lights = { { World::Id(w.ram), { 0, 1, 2, 3 } } }; w.Setup().buttons.push_back(up);
    w.engine.Use(w.settings); w.Run(1000); CHECK(w.ram->shown == Shown(4, 0x333333)); CHECK(w.mouse->shown == Shown(3, 0x666666)); int modes = w.ram->mode_changes;
    w.pads->Disconnect(Guitar); w.Run(2500); CHECK(w.ram->shown == Shown(4, 0x333333)); // it may be a short dropout
    w.Run(1500); CHECK(w.ram->shown == Shown(4, 0x666666)); CHECK(w.mouse->shown == Shown(3, 0x666666)); EQUAL(std::string(), w.engine.State().used);
    CHECK(World::Untouched(w.board)); int updates = w.ram->updates; w.Run(1000); EQUAL(updates, w.ram->updates); // a still picture is sent once
    w.pads->Connect(Guitar, "Guitar", PadKind::Guitar); w.Run(1000); CHECK(w.ram->shown == Shown(4, 0x333333)); EQUAL(modes, w.ram->mode_changes);
    w.pads->Disconnect(Guitar); w.Run(4000); w.settings.on = false; w.engine.Use(w.settings); w.Run(700); CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
}

TEST(TheBackgroundCanBeChangedWithoutAController)
{
    World w; w.pads->Disconnect(Guitar); Background& g = w.Setup().background; g.kind = Behind::Solid; g.colour = { 255, 255, 255 };
    auto shown = [&] { w.engine.Use(w.settings); w.Run(1500); return w.ram->shown; };
    for(auto [brightness, light] : { std::pair(100, 0xFFFFFFu), std::pair(80, 0xCCCCCCu), std::pair(20, 0x333333u), std::pair(0, 0u) }) { g.brightness = brightness; CHECK(shown() == Shown(4, light)); }
    g.brightness = 80; g.colour = { 0, 0, 255 }; CHECK(shown() == Shown(4, 0xCC0000));
    g.kind = Behind::Rainbow; g.speed = 0; Shown still = shown(); CHECK(still[0] != still[3]); CHECK(shown() == still);
    for(unsigned c : still) EQUAL(204, (int)std::max({ c & 255, c >> 8 & 255, c >> 16 & 255 }));
    g.speed = 60; CHECK(shown() != still);
    g.kind = Behind::Off; shown(); CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
}

TEST(WithoutAControllerTheLastUsedOneDecides)
{
    auto shown = [](std::string last, Behind guitar, Behind xbox)
    {
        World w; w.pads->Disconnect(Guitar); w.settings.last = last; w.Setup().background.brightness = 100;
        w.Setup().background.kind = guitar; w.Setup().background.colour = { 0, 0, 255 };
        w.settings.controllers[Xbox] = w.Setup(); w.settings.controllers[Xbox].background.kind = xbox; w.settings.controllers[Xbox].background.colour = { 0, 255, 0 };
        w.engine.Use(w.settings); w.Run(1500); return World::Untouched(w.ram) ? Before : w.ram->shown[0];
    };
    EQUAL(0xFF0000u, shown(Guitar, Behind::Solid, Behind::Solid)); EQUAL(0x00FF00u, shown(Xbox, Behind::Solid, Behind::Solid));
    EQUAL(Before, shown(Guitar, Behind::Off, Behind::Solid)); // no background: nothing is touched
    EQUAL(0x00FF00u, shown("", Behind::Solid, Behind::Solid)); EQUAL(0x00FF00u, shown("unknown", Behind::Solid, Behind::Solid)); // saved by version 1.0.0
}

TEST(AButtonCanBeTestedWhileTheBackgroundRests)
{
    World w; w.pads->Disconnect(Guitar); w.Setup().background.kind = Behind::Solid;
    ButtonLight up; up.input = "Up"; up.action = Action::Brightness; up.released = 50; up.lights = { { World::Id(w.ram), { 0, 1 } } }; w.Setup().buttons.push_back(up);
    w.engine.Use(w.settings); w.Run(1500); CHECK(w.ram->shown == Shown(4, 0x666666));
    w.engine.Test(Guitar, "A"); w.Run(800); CHECK((w.ram->shown == Shown{ 0x333333, 0x333333, RedLight, 0x666666 })); // as with the controller
    w.engine.Test("", ""); w.Run(4500); CHECK(w.ram->shown == Shown(4, 0x666666));
}

TEST(AnotherControllerTakesOverWhenPressed)
{
    World w; w.pads->Connect(Xbox, "Xbox controller", PadKind::Gamepad); w.Run(500);
    w.pads->Disconnect(Guitar); w.Run(1000); EQUAL(0, w.ram->service_mode); // only connected: wait for the guitar
    w.pads->Set(Xbox, { { "A", 1 } }); w.Run(700); CHECK(World::Restored(w.ram)); // has no setup
    EQUAL(Xbox, w.engine.State().used);
}

TEST(LightsAreGivenBackWhenOpenRGBCloses)
{
    for(int silent = 0; silent < 2; silent++)
    {
        World w; w.ram->silent = silent != 0; w.Setup().background.kind = Behind::Rainbow; w.engine.Use(w.settings); w.Run(1500); w.Press("A"); w.Run(83);
        w.engine.Close(); double start = w.now; while(!w.engine.Closed() && w.now < start + 3000) w.Run(4);
        CHECK(w.now - start < 1000);
        w.Run(200); // what the service still does afterwards
        EQUAL(1, w.ram->service_mode); CHECK(w.ram->service_colors == Shown(4, Before)); CHECK(World::Restored(w.mouse));
    }
}

TEST(RescansWhileLightsMove)
{
    World w; w.Setup().background.kind = Behind::Rainbow; w.engine.Use(w.settings); w.Run(500); w.Press("A");
    for(int i = 0; i < 6; i++) { w.Run(50 + i * 37); w.rgb.Rescan([&](unsigned r) { w.engine.ResourcesChanged(r); }, [&] { w.Run(30); }); }
    w.Run(800); w.Refetch();
    EQUAL(RedLight, w.ram->shown[2]); EQUAL(0, w.ram->service_mode);
    size_t pictures = w.ram->log.size(); w.Run(500); CHECK(w.ram->log.size() > pictures + 8);
    w.settings.on = false; w.engine.Use(w.settings); w.Run(700);
    CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
    CHECK(World::Untouched(w.Find("Board")));
}

TEST(ADeviceThatIsGoneIsLeftAlone)
{
    World w; w.Run(500); w.Press("A"); w.Run(10);
    Device ram = w.ram; w.rgb.list.erase(w.rgb.list.begin()); w.engine.ResourcesChanged(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED); ram->deleted = true;
    w.Run(500); w.Press("B"); w.Run(60); EQUAL(RedLight, w.mouse->shown[0]);
    w.settings.on = false; w.engine.Use(w.settings); w.Run(700); CHECK(World::Restored(w.mouse));
}

TEST(ADeviceInAnotherPortKeepsItsLights)
{
    World w; w.Run(300);
    Device old = w.mouse; w.rgb.list.erase(w.rgb.list.begin() + 1); w.engine.ResourcesChanged(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED); old->deleted = true; w.Run(300);
    w.mouse = w.rgb.Add("Mouse", "HID: port 9", 3, 17); w.engine.ResourcesChanged(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED); w.Run(500);
    w.Press("B"); w.Run(60); EQUAL(RedLight, w.mouse->shown.empty() ? 1 : w.mouse->shown[0]);
}

TEST(SlowDevicesNeverFallBehind)
{
    World w; w.ram->write_ms = 60; w.Setup().background.kind = Behind::Rainbow; w.Setup().background.speed = 100; w.engine.Use(w.settings); w.Run(1000);
    for(int i = 0; i < 40; i++)
    {
        w.Press("A"); double start = w.now; while(w.ram->shown[2] != RedLight && w.now < start + 500) w.Run(1);
        if(w.now - start > 130) Tests::Fail(__FILE__, __LINE__, "a press took " + std::to_string(w.now - start) + " ms");
        w.Run(30 + i * 7); w.Press("A", 0); w.Run(90 + i * 3);
    }
    CHECK(w.ram->most_waiting <= 2); // a change of mode and the first picture
}

TEST(QuickTapsLeaveNoLightOn)
{
    World w; w.Run(500);
    for(int i = 0; i < 200; i++)
    {
        size_t before = w.ram->log.size();
        w.Press("A"); if(i % 4) w.Run(i % 23); w.Press("A", 0); w.Run(i % 5 ? 40 + i % 60 : 300);
        if(i % 5) continue;
        bool seen = false; for(size_t n = before; n < w.ram->log.size(); n++) seen |= w.ram->log[n].second[2] != 0;
        if(!seen || w.ram->shown[2] != Dark) Tests::Fail(__FILE__, __LINE__, "tap " + std::to_string(i) + (seen ? " stays on" : " was not shown"));
    }
}

TEST(LightingChosenMeanwhileIsWhatIsGivenBack)
{
    World w; w.Run(500);
    w.ram->Foreign(1, 0x123456); w.Run(600); // a profile with an effect
    EQUAL(0, w.ram->service_mode); w.Press("A"); w.Run(80); CHECK((w.ram->shown == Shown{ 0, 0, RedLight, 0 }));
    w.mouse->Foreign(-1, 0x777777); w.Run(500); CHECK(w.mouse->shown == Shown(3, Dark)); // single colors
    w.settings.on = false; w.engine.Use(w.settings); w.Run(700);
    CHECK(World::Restored(w.ram, 1, 0x123456)); CHECK(World::Restored(w.mouse, 1, 0x777777));
}

TEST(ItStopsInsistingWhenSomethingElseKeepsChangingTheLights)
{
    World w; w.Run(500); int updates = w.ram->updates, modes = w.mouse->mode_changes;
    for(int i = 0; i < 60; i++) { w.ram->Foreign(-1, 0x100000 + i); w.mouse->Foreign(1, 0x200000 + i); w.Run(50); }
    CHECK(w.ram->updates - updates <= 5); CHECK(w.mouse->mode_changes - modes <= 5);
    EQUAL(2u, w.engine.State().disturbed.size());
    w.Run(11000); w.Press("A"); w.Press("B"); w.Run(500); // it is quiet again
    EQUAL(RedLight, w.ram->shown[2]); EQUAL(RedLight, w.mouse->shown[0]); EQUAL(0, w.mouse->service_mode); EQUAL(0u, w.engine.State().disturbed.size());
}

TEST(AButtonCanBeTestedWithoutTheController)
{
    World w; w.pads->Disconnect(Guitar); w.Run(3500); CHECK(World::Untouched(w.ram) || World::Restored(w.ram));
    w.engine.Test(Guitar, "A"); w.Run(400); EQUAL(RedLight, w.ram->shown[2]);
    w.engine.Test("", ""); w.Run(400); EQUAL(Dark, w.ram->shown[2]);
    w.Run(4000); CHECK(World::Restored(w.ram));
}

TEST(TheListOfDevicesFollowsChanges)
{
    World w; w.fan->modes = { "Static", "Rainbow" }; w.board->hidden = true; w.board->matrix.height = 2; w.Run(200);
    EngineState s = w.engine.State(); EQUAL(2u, s.devices.size()); EQUAL(1, s.left_out); EQUAL(std::string("Light 3"), s.devices[0].names[2]);
    CHECK((s.devices[0].rows == std::vector<std::vector<int>>{ { 0, 1, 2, 3 } }));
    unsigned map[] = { 0, 0xFFFFFFFF, 1, 0xFFFFFFFF, 2, 3 }; w.ram->matrix.Set(2, 3, map);
    { std::lock_guard<std::mutex> l(w.ram->data); w.ram->colors.assign(6, 0); w.ram->service_colors.assign(6, 0); }
    w.ram->Signal(RGBCONTROLLER_UPDATE_REASON_CONFIGUREZONE); w.Run(300);
    EngineState t = w.engine.State(); CHECK(t.devices_version != s.devices_version); EQUAL(6u, t.devices[0].names.size());
    CHECK((t.devices[0].rows == std::vector<std::vector<int>>{ { 0, -1, 1 }, { -1, 2, 3 }, { 4, 5 } })); // lights without a place come last
}

TEST(HeldColoursAlternateOnStripsAndKeyboards)
{
    World w; Device strips = w.rgb.Add("Strips", "HID: 5", 14), keys = w.rgb.Add("Keyboard", "HID: 6", 7); strips->zones = { 6, 6, 1, 1 };
    unsigned map[] = { 0, 1, 2, 3, 4, 0xFFFFFFFF, 5, 6 }; keys->matrix.Set(2, 4, map); const RGBColor r = RedLight, g = 0x00FF00;
    ControllerSetup& s = w.Setup(); s.groups = 2; s.buttons[1].colour = { 0, 255, 0 };
    for(auto& b : s.buttons) { b.lights.clear(); for(int i = 0; i < 14; i++) b.lights[World::Id(strips)].push_back(i); b.lights[World::Id(keys)] = { 0, 1, 2, 3, 4, 5, 6 }; }
    w.engine.Use(w.settings); w.Run(500); w.pads->Set(Guitar, { { "A", 1 }, { "B", 1 } }); w.Run(150);
    CHECK((strips->shown == Shown{ r, r, r, g, g, g, r, r, r, g, g, g, r, g })); CHECK((keys->shown == Shown{ r, r, g, g, r, g, g })); // straight columns
}

TEST(SingleLightsShareALine)
{
    World w; Device d = w.rgb.Add("Many zones", "HID: 4", 9); d->zones = { 0, 1, 1, 3, 1, 1, 0, 2 }; w.Run(200);
    CHECK((w.engine.State().devices.back().rows == std::vector<std::vector<int>>{ { 0, 1 }, { 2, 3, 4 }, { 5, 6 }, { 7, 8 } }));
}

TEST(DevicesOfTheSameKindCanBeToldApart)
{
    World w; w.rgb.Add("RAM", "I2C: SMBus, address 0x72", 4, 25); w.rgb.Add("Fan", "HID: port 3", 2); w.Run(200);
    std::string labels; std::set<DeviceId> ids; for(auto& d : w.engine.State().devices) { labels += d.label + "|"; ids.insert(d.id); }
    EQUAL(std::string("RAM 1|Mouse|Board|Fan 1|RAM 2|Fan 2|"), labels); EQUAL(6u, ids.size());
}

TEST(ItWorksOnItsOwnThreadWhileOpenRGBRescans)
{
    World w; w.Setup().background.kind = Behind::Rainbow; w.engine.Use(w.settings);
    std::atomic<bool> stop{ false };
    std::thread service([&] { Pause p; while(!stop) { w.rgb.Tick(Pause::Now()); p.Wait(1); } });
    w.engine.Start();
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    std::thread player([&] { for(int i = 0; i < 100 && !stop; i++) { w.Press("A", i % 2); std::this_thread::sleep_for(std::chrono::milliseconds(13)); } });
    for(int i = 0; i < 5; i++) { std::this_thread::sleep_for(std::chrono::milliseconds(120)); w.rgb.Rescan([&](unsigned r) { w.engine.ResourcesChanged(r); }, [] { std::this_thread::sleep_for(std::chrono::milliseconds(5)); }); }
    player.join(); w.Press("A"); std::this_thread::sleep_for(std::chrono::milliseconds(400));
    w.Refetch(); { std::lock_guard<std::mutex> l(w.ram->data); EQUAL(RedLight, w.ram->shown[2]); }
    double start = Pause::Now(); w.engine.Stop(); CHECK(Pause::Now() - start < 1300);
    std::this_thread::sleep_for(std::chrono::milliseconds(150)); stop = true; service.join();
    CHECK(World::Restored(w.ram)); CHECK(World::Restored(w.mouse));
    for(auto& d : w.rgb.list) EQUAL(0u, d->callbacks.size());
}
