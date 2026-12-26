#include "Test.h"
#include "../src/Pads.h"

namespace { using List = std::vector<std::string>; }

TEST(AButtonThatStaysOnDoesNotLockOutOtherControllers)
{
    PadUse guitar, throttle, tilted; std::vector<PadUse*> all{ &throttle, &guitar };
    throttle.Update({ { "1", 1 } }, 0); guitar.Update({ { "A", 0 } }, 0);
    CHECK(PadUse::Choose(all, nullptr, 0) == &throttle); // the first one to begin with
    guitar.Update({ { "A", 1 } }, 100); throttle.Update({ { "1", 1 } }, 100);
    EQUAL(std::string("A"), guitar.Rose());
    CHECK(PadUse::Choose(all, &throttle, 100) == &guitar); // a switch that was on all along is not being used
    guitar.Update({ { "A", 1 } }, 500); throttle.Update({ { "1", 0 } }, 500);
    CHECK(PadUse::Choose(all, &guitar, 500) == &guitar); // letting go is not using
    guitar.Update({ { "A", 1 } }, 600); throttle.Update({ { "1", 1 } }, 600);
    CHECK(PadUse::Choose(all, &guitar, 600) == &guitar); // not taken over while a button is held
    guitar.Update({ { "A", 0 } }, 700); throttle.Update({ { "1", 1 } }, 700);
    CHECK(PadUse::Choose(all, &guitar, 700) == &guitar); // nor by just staying on
    CHECK(PadUse::Choose({ &throttle }, &guitar, 800) == &throttle); // unplugged
    CHECK(PadUse::Choose({}, &guitar, 800) == nullptr);
    tilted.Update({ { "Tilt", 0 } }, 0); tilted.Update({ { "Tilt", 1 } }, 100);
    CHECK(PadUse::Choose({ &throttle, &tilted }, &throttle, 5000) == &throttle); // tilting is not playing
}

TEST(HeldButtonsStayHeldBetweenReadings)
{
    PressMemory m;
    m.Add({ { "A", 1 }, { "B", 0 } });
    for(int i = 0; i < 3; i++) EQUAL(1.0, m.Take()["A"]); // asked faster than the controller is read
    m.Add({ { "A", 0 }, { "B", 1 } }); m.Add({ { "A", 0 }, { "B", 0 } });
    Inputs t = m.Take(); EQUAL(0.0, t["A"]); EQUAL(1.0, t["B"]); EQUAL(0.0, m.Take()["B"]); // a tap between two calls is seen once
    m.Add({ { "A", 1 } }); m.Clear(); EQUAL(0u, m.Take().size()); // another controller
}

TEST(ControllersWithoutAProductNumberGetTheirOwnId)
{
    List listed{ "VID_1430&PID_2883", "VID_1430&PID_2806", "VID_045E&PID_0B13" };
    EQUAL(std::string("VID_045E&PID_028E"), IdFor(0x045E, 0x028E, 1, {}, {}, false));
    EQUAL(std::string("VID_1430&PID_2883"), IdFor(0x1430, 0, 7, listed, {}, false));
    EQUAL(std::string("VID_1430&PID_2806"), IdFor(0x1430, 0, 8, listed, { "VID_1430&PID_2883" }, false)); // not one that is taken
    EQUAL(std::string(), IdFor(0x1430, 0, 7, {}, {}, false)); // Windows has not listed it yet: wait
    EQUAL(std::string("XINPUT_7"), IdFor(0x1430, 0, 7, {}, {}, true)); // it never was listed
    EQUAL(std::string("XINPUT_7"), IdFor(0, 0, 7, listed, {}, false)); // nothing to wait for
}

TEST(ConnectedControllersAreListedFirst)
{
    Settings s; s.controllers["VID_2"].name = "Wheel"; s.controllers["VID_1430&PID_2883"].name = "Guitar"; s.controllers["VID_9999&PID_0001"].name = "Guitar"; s.controllers["VID_1"].name = "drums";
    std::vector<PadState> on{ { "VID_3", "Pad", PadKind::Gamepad, {} }, { "VID_3", "Pad", PadKind::Gamepad, {} }, { "VID_1430&PID_2883", "Guitar", PadKind::Guitar, {} } };
    std::string text;
    for(auto& e : ControllerEntry::List(on, "VID_1430&PID_2883", s)) text += e.name + (e.in_use ? "+" : e.connected ? "" : "-") + "|";
    EQUAL(std::string("Pad (2)|Guitar 1430:2883+|drums-|Guitar 9999:0001-|Wheel-|"), text);
}

TEST(SticksTriggersAndButtonsAreRead)
{
    Inputs rests; XReading r; r.buttons = 0x1000 | 0x0001; r.left_trigger = 255; r.right_trigger = 51; r.left_x = -32768; r.left_y = 3000; r.right_y = 32767;
    Inputs d = FromXInput(PadKind::Gamepad, r, rests);
    EQUAL(1.0, d["A"]); EQUAL(1.0, d["Up"]); EQUAL(0.0, d["B"]); EQUAL(1.0, d["LT"]); NEAR_TO(.2, d["RT"], .001);
    EQUAL(1.0, d["LX-"]); EQUAL(0.0, d["LX+"]); EQUAL(0.0, d["LY+"]); EQUAL(1.0, d["RY+"]);
    EQUAL(0u, d.count("Whammy"));
}

TEST(WhammyAndTiltAreMeasuredFromWhereTheyRest)
{
    Inputs rests; XReading r; r.right_x = -32768; r.right_y = -5000;
    Inputs d = FromXInput(PadKind::Guitar, r, rests);
    EQUAL(0.0, d["Whammy"]); EQUAL(0.0, d["Tilt"]); EQUAL(0u, d.count("RX+")); EQUAL(0u, d.count("LT"));
    r.right_x = 32767; EQUAL(1.0, FromXInput(PadKind::Guitar, r, rests)["Whammy"]);
    Inputs other; r.right_x = 0; EQUAL(0.0, FromXInput(PadKind::Guitar, r, other)["Whammy"]); // one that rests in the middle
}

TEST(DirectionPadsBecomeFourDirections)
{
    auto hat = [](long v, long min, long max) { Inputs d; SetHat(d, v, min, max); std::string s; for(const char* k : { "Up", "Right", "Down", "Left" }) if(d[k] > 0) s += k[0]; return s + "|"; };
    std::string s; for(long v = 0; v < 9; v++) s += hat(v, 0, 7);
    EQUAL(std::string("U|UR|R|RD|D|DL|L|UL||"), s);
    s = ""; for(long v : { 0, 1, 5, 8, 9 }) s += hat(v, 1, 8);
    EQUAL(std::string("|U|D|UL||"), s); // some count from 1
    s = ""; for(long v = 0; v < 5; v++) s += hat(v, 0, 3);
    EQUAL(std::string("U|R|D|L||"), s); // four positions
    EQUAL(std::string("|"), hat(0, 0, 0)); // no range given
}
