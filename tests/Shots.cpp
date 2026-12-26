#include "FakeOpenRGB.h"
#include <QtTest>
#include "../src/LightsView.h"
#include "../src/Store.h"
#include "../src/Tab.h"

/// Tests.exe shots <folder> [dark]: draws the tab with pretend devices, for the README and for looking at it.
int Shots(const std::string& folder, bool dark)
{
    QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    FakeOpenRGB rgb; rgb.folder = std::filesystem::temp_directory_path() / ("gcp-shots-" + std::to_string(QCoreApplication::applicationPid()));
    std::vector<DeviceId> ram;
    for(int i = 1; i <= 4; i++) { std::string at = "I2C: SMBus, address 0x7" + std::to_string(i); rgb.Add("ENE DRAM", at, 8); ram.push_back({ "ENE DRAM", at }); }
    rgb.Add("Logitech G203 Lightsync", "HID: 1", 3); rgb.Add("B650M AORUS ELITE AX ICE", "HID: 2", 4);
    Device keys = rgb.Add("Keyboard", "HID: 3", 61);
    std::vector<unsigned> map; const std::vector<std::vector<int>> gaps{ {}, {}, { 12 }, { 1 , 12 }, { 3, 4, 6, 7, 8, 9 } }; unsigned n = 0;
    for(auto& g : gaps) for(int x = 0; x < 14; x++) map.push_back(n >= 61 || std::find(g.begin(), g.end(), x) != g.end() ? 0xFFFFFFFF : n++);
    keys->matrix.Set(5, 14, map.data());
    Settings s; ControllerSetup& g = s.controllers["VID_1430&PID_2883"]; g.name = "Guitar"; g.kind = PadKind::Guitar; g.background.kind = Behind::Rainbow; g.background.brightness = 40;
    int at = 0;
    for(const char* i : { "A", "B", "Y", "X", "LB" })
    {
        ButtonLight b; b.input = i; b.colour = ColourOf(i);
        if(at < 4) b.lights[ram[at]] = { 0, 1, 2, 3, 4, 5, 6, 7 }; else b.lights[{ "Logitech G203 Lightsync", "HID: 1" }] = { 0, 1, 2 };
        for(int y = 0; y < 5; y++) for(int x = 0; x < 14; x++) if(x * 5 / 14 == at && map[y * 14 + x] < 61) b.lights[{ "Keyboard", "HID: 3" }].push_back((int)map[y * 14 + x]);
        g.buttons.push_back(b); at++;
    }
    ButtonLight up; up.input = "Up"; up.action = Action::Brightness; for(auto& d : ram) up.lights[d] = { 0, 1, 2, 3, 4, 5, 6, 7 }; g.buttons.push_back(up);
    ButtonLight down = up; down.input = "Down"; g.buttons.push_back(down);
    s.controllers["VID_1BAD&PID_0003"].name = "Drum kit"; s.controllers["VID_1BAD&PID_0003"].kind = PadKind::Drums;
    Store(rgb.folder / "plugins" / "settings" / "GameControllers.json").Save(s);

    std::atomic<bool> stop{ false }; std::thread service([&] { Pause p; while(!stop) { rgb.Tick(Pause::Now()); p.Wait(1); } });
    {
        FakePads* pads = new FakePads; pads->Connect("VID_1430&PID_2883", "Guitar", PadKind::Guitar); pads->Connect("VID_045E&PID_028E", "Xbox controller", PadKind::Gamepad);
        Tab tab(&rgb, std::unique_ptr<PadSource>(pads)); tab.setAttribute(Qt::WA_DontShowOnScreen); tab.resize(980, 560); tab.show(); QTest::qWait(500); pads->Set("VID_1430&PID_2883", { { "B", 1 } }); QTest::qWait(200);
        auto shot = [&](const std::string& name) { QTest::qWait(150); tab.grab().save(QString::fromStdString(folder + "/" + name + ".png")); };
        shot("color"); tab.findChild<QListWidget*>()->setCurrentRow(5); shot("brightness"); tab.resize(620, 480); shot("small");
        tab.resize(2540, 1330); shot("large");
        tab.resize(980, 560); tab.findChild<QTabBar*>()->setCurrentIndex(1); shot("new-controller");
    }
    stop = true; service.join(); std::error_code e; std::filesystem::remove_all(rgb.folder, e);
    return 0;
}
