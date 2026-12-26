#include "Test.h"
#include "../src/Setup.h"
#include "../src/Store.h"
#include <fstream>
#include <iterator>
#include <process.h>
#include <share.h>
namespace fs = std::filesystem;

namespace
{
const DeviceId Ram{ "ENE DRAM", "I2C: 0x71" }, Ram2{ "ENE DRAM", "I2C: 0x73" }, Mouse{ "Logitech G203", "HID: port 1" };

Settings Example()
{
    Settings s; s.on = false; s.last = "VID_1430&PID_2883";
    ControllerSetup& g = s.controllers["VID_1430&PID_2883"];
    g.name = "Guitar"; g.kind = PadKind::Guitar; g.background = { Behind::Rainbow, { 1, 2, 3 }, 70, 20 }; g.groups = 12;
    ButtonLight a; a.input = "A"; a.colour = { 0, 255, 32 }; a.lights = { { Ram, { 0, 3, 7 } }, { Mouse, { 1 } } };
    ButtonLight up; up.input = "Up"; up.action = Action::Brightness; up.pressed = 90; up.released = 10; up.transition_ms = 2000; up.lights = { { Ram, { 2 } } };
    g.buttons = { a, up };
    return s;
}

struct Folder
{
    fs::path path;
    Folder() { static int n = 0; path = fs::temp_directory_path() / ("gcp-tests-" + std::to_string(_getpid()) + "-" + std::to_string(n++)); fs::remove_all(path); fs::create_directories(path); }
    ~Folder() { std::error_code e; fs::remove_all(path, e); }
};
void Put(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
std::string Get(const fs::path& p) { std::ifstream f(p, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
}

TEST(SetupsComeBackAsTheyWereSaved)
{
    Settings s = FromJson(ToJson(Example()));
    CHECK(!s.on); EQUAL(std::string("VID_1430&PID_2883"), s.last);
    EQUAL(1u, s.controllers.size());
    ControllerSetup& g = s.controllers["VID_1430&PID_2883"];
    EQUAL(std::string("Guitar"), g.name); CHECK(g.kind == PadKind::Guitar); EQUAL(12, g.groups);
    CHECK(g.background.kind == Behind::Rainbow); EQUAL(70, g.background.brightness); EQUAL(20, g.background.speed); EQUAL(std::string("#010203"), ToHex(g.background.colour));
    EQUAL(2u, g.buttons.size());
    CHECK(g.buttons[0].lights == Example().controllers.begin()->second.buttons[0].lights);
    EQUAL(std::string("#00FF20"), ToHex(g.buttons[0].colour));
    CHECK(g.buttons[1].action == Action::Brightness); EQUAL(90, g.buttons[1].pressed); EQUAL(10, g.buttons[1].released); EQUAL(2000, g.buttons[1].transition_ms);
    EQUAL(ToJson(Example()), ToJson(s));
}

TEST(ValuesThatMakeNoSenseAreReplaced)
{
    Settings s = FromJson(R"({"on":"yes","last":[1],"controllers":{"x":{"name":7,"kind":"spoon","background":[],"buttons":[
        {"input":"A","action":"explode","color":"greenish","pressed":900,"released":-4,"transition_ms":1e99,"lights":[{"device":"M","location":"","lights":[3,1,1,-2,"x",2.5]},{"location":"nowhere"},5]},
        {"input":"A","color":"#112233"}, {"input":""}, 12, {"no":"input"}]}, "y":3, "few":{"groups":-3}, "many":{"groups":1e9}, "none":{"groups":"x"}}})");
    CHECK(s.on); CHECK(s.last.empty());
    EQUAL(4u, s.controllers.size()); EQUAL(1, s.controllers["few"].groups); EQUAL(ControllerSetup::MostGroups, s.controllers["many"].groups); EQUAL(6, s.controllers["none"].groups);
    ControllerSetup& c = s.controllers["x"];
    EQUAL(std::string("Controller"), c.name); CHECK(c.kind == PadKind::Other); CHECK(c.background.kind == Behind::Off);
    EQUAL(1u, c.buttons.size());
    ButtonLight& b = c.buttons[0];
    CHECK(b.action == Action::Colour); CHECK(b.colour == ButtonLight().colour);
    EQUAL(100, b.pressed); EQUAL(0, b.released); EQUAL(ButtonLight::MaxTransitionMs, b.transition_ms);
    EQUAL(1u, b.lights.size());
    CHECK((b.lights.begin()->second == std::vector<int>{ 1, 3 }));
}

TEST(TextThatIsNoSettingsFileIsRefused)
{
    for(const char* text : { "", "{", "[]", "12", "{\"controllers\":" })
    {
        bool refused = false;
        try { FromJson(text); } catch(const std::exception&) { refused = true; }
        if(!refused) Tests::Fail(__FILE__, __LINE__, std::string("accepted ") + text);
    }
}

TEST(EntriesOfNewerVersionsSurvive)
{
    std::string text = R"({"future":1,"controllers":{"x":{"future":2,"background":{"future":3},"buttons":[{"input":"A","future":{"a":[4]}}]}}})";
    auto j = nlohmann::json::parse(ToJson(FromJson(text)));
    EQUAL(1, j["future"].get<int>()); EQUAL(2, j["controllers"]["x"]["future"].get<int>());
    EQUAL(3, j["controllers"]["x"]["background"]["future"].get<int>());
    EQUAL(4, j["controllers"]["x"]["buttons"][0]["future"]["a"][0].get<int>());
}

TEST(DevicesWithInvalidNamesCanBeSaved)
{
    std::string odd = CleanText("Caf\xE9 light");
    Settings s = Example(); s.controllers.begin()->second.buttons[0].lights = { { { odd, "" }, { 1 } } };
    Settings back = FromJson(ToJson(s));
    EQUAL(odd, back.controllers.begin()->second.buttons[0].lights.begin()->first.name);
    EQUAL(std::string("Tast\xC3\xA4tur"), CleanText("Tast\xC3\xA4tur"));
}

TEST(TheFileIsWrittenAndReadBack)
{
    Folder f; fs::path file = f.path / "deeper" / "GameControllers.json";
    Store a(file);
    EQUAL(0u, a.Load().controllers.size()); EQUAL(std::string(), a.Problem());
    CHECK(a.Save(Example()));
    Store b(file);
    EQUAL(ToJson(Example()), ToJson(b.Load())); EQUAL(std::string(), b.Problem());
    EQUAL(1, (int)std::distance(fs::directory_iterator(file.parent_path()), fs::directory_iterator())); // nothing left over
}

TEST(AnUnreadableFileIsSetAside)
{
    Folder f; fs::path file = f.path / "s.json";
    for(const char* text : { "{ broken", "also broken" })
    {
        Put(file, text);
        Store s(file);
        EQUAL(0u, s.Load().controllers.size());
        CHECK(!s.Problem().empty());
        CHECK(s.Save(Example()));
    }
    EQUAL(std::string("{ broken"), Get(f.path / "s.json.bad"));
    EQUAL(std::string("also broken"), Get(f.path / "s.json.bad2"));
}

TEST(AFileThatCannotEvenBeSetAsideIsNotOverwritten)
{
    Folder f; fs::path file = f.path / "s.json"; Put(file, ToJson(Example()));
    FILE* locked = _wfsopen(file.c_str(), L"rb", _SH_DENYRW);
    CHECK(locked != nullptr);
    Store s(file);
    s.Load();
    std::fclose(locked);
    CHECK(!s.Save(Settings())); CHECK(!s.Problem().empty());
    EQUAL(ToJson(Example()), Get(file));
}

TEST(AFailedWriteKeepsTheOldFile)
{
    Folder f; fs::path file = f.path / "s.json";
    Store s(file); s.Load(); CHECK(s.Save(Example()));
    fs::create_directories(f.path / "s.json.new" / "in the way");
    CHECK(!s.Save(Settings())); CHECK(!s.Problem().empty());
    EQUAL(ToJson(Example()), Get(file));
    fs::remove_all(f.path / "s.json.new");
    CHECK(s.Save(Settings())); EQUAL(std::string(), s.Problem());
}

TEST(AFileOfANewerVersionIsKeptAsACopy)
{
    Folder f; fs::path file = f.path / "s.json"; std::string text = R"({"version":2,"controllers":{"x":{"name":"Pad","buttons":[{"input":"A","action":"sparkle"}]}}})";
    Put(file, text);
    Store s(file); Settings v = s.Load();
    EQUAL(1u, v.controllers.size());
    CHECK(s.Save(v));
    EQUAL(text, Get(f.path / "s.json.newer"));
}

TEST(InputsHaveTheNamesPeopleUse)
{
    EQUAL(std::string("Green"), NameOf(PadKind::Guitar, "A")); EQUAL(std::string("Strum up"), NameOf(PadKind::Guitar, "Up"));
    EQUAL(std::string("Kick pedal"), NameOf(PadKind::Drums, "LB")); EQUAL(std::string("A"), NameOf(PadKind::Gamepad, "A"));
    EQUAL(std::string("Left stick up"), NameOf(PadKind::Gamepad, "LY+")); EQUAL(std::string("Button 7"), NameOf(PadKind::Other, "7")); EQUAL(std::string("D-pad left"), NameOf(PadKind::Other, "Left"));
    for(PadKind k : { PadKind::Other, PadKind::Gamepad, PadKind::Guitar, PadKind::Drums })
    {
        std::map<std::string, int> names;
        for(auto& i : InputsOf(k)) if(names[NameOf(k, i)]++) Tests::Fail(__FILE__, __LINE__, "two inputs are called " + NameOf(k, i));
        CHECK(names.size() >= 10);
    }
}

TEST(DevicesAreFoundAgainInAnotherPort)
{
    Settings s = Example();
    DeviceId moved{ Mouse.name, "HID: port 9" };
    auto m = Match(s, { Ram2, Ram, moved });
    CHECK(m[Ram] == Ram); CHECK(m[Mouse] == moved);
    Lights l = Moved(s.controllers.begin()->second.buttons[0].lights, m);
    CHECK((l == Lights{ { Ram, { 0, 3, 7 } }, { moved, { 1 } } }));
    // Not present at all: nothing takes its place, and its lights stay in the setup.
    m = Match(s, { Ram });
    EQUAL(0u, m.count(Mouse));
    CHECK(Moved(s.controllers.begin()->second.buttons[0].lights, m).count(Mouse) == 1);
    // One that is there under its own name is never given to another.
    s.controllers["other"].buttons.push_back({ "B", { { Ram2, { 1 } } } });
    m = Match(s, { Ram2 });
    CHECK(m[Ram2] == Ram2); EQUAL(0u, m.count(Ram));
}
