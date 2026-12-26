#include "Test.h"
#include "../src/Picture.h"
#include <cstdlib>

namespace
{
const DeviceId Ram{ "RAM", "1" }, Mouse{ "Mouse", "2" }, Fan{ "Fan", "3" };
const std::vector<DeviceLayout> Devices{ { Ram, { 0, .25, .5, .75 } }, { Mouse, { 0, .5 } }, { Fan, { 0 } } };
const Rgb Red{ 255, 0, 0 }, Green{ 0, 255, 0 }, White{ 255, 255, 255 }, Black{};

ButtonLight Button(std::string input, Rgb c, Lights l) { ButtonLight b; b.input = input; b.colour = c; b.lights = l; return b; }
ButtonLight Dimmer(std::string input, int released, int pressed, int ms, Lights l) { ButtonLight b; b.input = input; b.action = Action::Brightness; b.released = released; b.pressed = pressed; b.transition_ms = ms; b.lights = l; return b; }
ControllerSetup Setup(std::vector<ButtonLight> b, Background g = {}) { ControllerSetup s; s.buttons = b; s.background = g; return s; }
Background Solid(Rgb c, int brightness = 100) { Background b; b.kind = Behind::Solid; b.colour = c; b.brightness = brightness; return b; }
}

TEST(AButtonLightsItsOwnLightsOnly)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 1 } }, { Mouse, { 0, 1 } } }), Button("B", Green, { { Ram, { 2 } } }) });
    auto f = p.Step(s, Devices, { { "A", 1 } }, .004);
    EQUAL(2u, f.size()); // the fan has no light in this setup and is left alone
    CHECK((f[Ram].colours == Colours{ Black, Red, Black, Black }));
    CHECK((f[Mouse].colours == Colours{ Red, Red }));
}

TEST(LightsThatDoNotExistAreIgnored)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 1, 99 } }, { { "Gone", "" }, { 0 } } }) });
    auto f = p.Step(s, Devices, { { "A", 1 } }, .004);
    EQUAL(1u, f.size()); EQUAL(4u, f[Ram].colours.size());
}

TEST(OnlyNewPressesAreUrgent)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 1 } } }), Dimmer("Up", 20, 100, 100, { { Mouse, { 0 } } }) });
    auto f = p.Step(s, Devices, {}, .004); CHECK(!f[Ram].urgent && !f[Mouse].urgent);
    f = p.Step(s, Devices, { { "A", 1 } }, .004); CHECK(f[Ram].urgent && !f[Mouse].urgent);
    f = p.Step(s, Devices, { { "A", 1 } }, .004); CHECK(!f[Ram].urgent);
    f = p.Step(s, Devices, { { "Up", 1 } }, .004); CHECK(!f[Ram].urgent && f[Mouse].urgent);
}

TEST(ReleasedButtonsFadeOutQuickly)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 0 } } }) });
    p.Step(s, Devices, { { "A", 1 } }, .004);
    int half = p.Step(s, Devices, {}, .06)[Ram].colours[0].r;
    NEAR_TO(128, half, 3);
    CHECK(p.Step(s, Devices, {}, .061)[Ram].colours[0] == Black);
}

TEST(HalfPressedIsHalfTheEffect)
{
    Picture p; auto s = Setup({ Button("LT", Red, { { Ram, { 0 } } }), Dimmer("RT", 0, 100, 0, { { Mouse, { 0 } } }) }, Solid(White));
    auto f = p.Step(s, Devices, { { "LT", .5 }, { "RT", .5 } }, .004);
    CHECK((f[Ram].colours[0] == Rgb{ 255, 128, 128 }));
    CHECK((f[Mouse].colours[0] == Rgb{ 128, 128, 128 }));
}

TEST(TheColourPressedLastWins)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 0 } } }), Button("B", Green, { { Ram, { 0 } } }) });
    p.Step(s, Devices, { { "B", 1 } }, .01);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, .01)[Ram].colours[0] == Red);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, 5)[Ram].colours[0] == Red);
    p.Step(s, Devices, { { "B", 1 } }, 1);
    CHECK(p.Step(s, Devices, { { "B", 1 } }, 1)[Ram].colours[0] == Green); // still held
    p.Step(s, Devices, { { "A", 1 } }, 1);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, .01)[Ram].colours[0] == Green);
}

TEST(BrightnessIsAppliedAfterColour)
{
    Picture p; auto s = Setup({ Dimmer("Up", 50, 100, 0, { { Ram, { 0, 1 } } }), Button("A", Red, { { Ram, { 0 } } }) }, Solid(White));
    auto f = p.Step(s, Devices, { { "A", 1 } }, .01);
    CHECK((f[Ram].colours == Colours{ { 128, 0, 0 }, { 128, 128, 128 }, White, White }));
    f = p.Step(s, Devices, { { "A", 1 }, { "Up", 1 } }, .01);
    CHECK((f[Ram].colours == Colours{ Red, White, White, White }));
}

TEST(BrightnessMovesAtItsOwnSpeedBothWays)
{
    Picture p; auto s = Setup({ Dimmer("Up", 0, 100, 1000, { { Ram, { 0 } } }) }, Solid(White));
    auto at = [&](Inputs i, double t) { return (int)p.Step(s, Devices, i, t)[Ram].colours[0].r; };
    EQUAL(0, at({}, 1));
    NEAR_TO(64, at({ { "Up", 1 } }, .25), 1);
    NEAR_TO(191, at({ { "Up", 1 } }, .5), 1);
    EQUAL(255, at({ { "Up", 1 } }, .5));
    NEAR_TO(128, at({}, .5), 1);
    EQUAL(0, at({}, .5));
}

TEST(AShortTapStillReachesFullBrightness)
{
    Picture p; auto s = Setup({ Dimmer("Up", 0, 100, 200, { { Ram, { 0 } } }) }, Solid(White));
    int most = p.Step(s, Devices, { { "Up", 1 } }, .01)[Ram].colours[0].r, last = 0;
    for(int i = 0; i < 100; i++) most = std::max(most, last = p.Step(s, Devices, {}, .01)[Ram].colours[0].r);
    EQUAL(255, most); EQUAL(0, last);
}

TEST(RestingBrightnessButtonsDoNotDarkenEachOther)
{
    Picture p; auto s = Setup({ Dimmer("Up", 20, 100, 0, { { Ram, { 0 } } }), Dimmer("Down", 20, 80, 0, { { Ram, { 0 } } }) }, Solid(White));
    EQUAL(255, (int)p.Step(s, Devices, { { "Up", 1 } }, .01)[Ram].colours[0].r);
    EQUAL(204, (int)p.Step(s, Devices, { { "Down", 1 } }, .01)[Ram].colours[0].r);
    EQUAL(51, (int)p.Step(s, Devices, {}, .01)[Ram].colours[0].r);
}

TEST(AHeldButtonIsSteady)
{
    Picture p; auto s = Setup({ Dimmer("Up", 100, 25, 50, { { Ram, { 0 } } }), Button("A", Red, { { Mouse, { 0 } } }) }, Solid(White));
    for(int i = 0; i < 40; i++) p.Step(s, Devices, { { "Up", 1 }, { "A", 1 } }, .01);
    for(int i = 0; i < 40; i++)
    {
        auto f = p.Step(s, Devices, { { "Up", 1 }, { "A", 1 } }, .01);
        EQUAL(64, (int)f[Ram].colours[0].r); CHECK(f[Mouse].colours[0] == Red);
    }
}

TEST(TheBackgroundHasItsOwnBrightness)
{
    Picture p; auto s = Setup({ Button("A", White, { { Ram, { 0 } } }) }, Solid(White, 40));
    auto f = p.Step(s, Devices, { { "A", 1 } }, .01);
    CHECK((f[Ram].colours == Colours{ White, { 102, 102, 102 }, { 102, 102, 102 }, { 102, 102, 102 } }));
}

TEST(WithoutAControllerTheBackgroundIsFullyBright)
{
    Picture p; auto s = Setup({ Dimmer("Up", 50, 100, 100, { { Ram, { 0 } } }), Button("A", Red, { { Ram, { 1 } } }) }, Solid(White, 40));
    auto shown = [&](bool resting, double t) { return p.Step(s, Devices, {}, t, resting)[Ram].colours; };
    CHECK((shown(false, 1) == Colours{ { 51, 51, 51 }, { 102, 102, 102 }, { 102, 102, 102 }, { 102, 102, 102 } }));
    int between = shown(true, .1)[0].r; CHECK(between > 60 && between < 200); CHECK(p.Moving()); // not a jump
    CHECK((shown(true, 1) == Colours{ White, White, White, White })); CHECK(!p.Moving());
    between = shown(false, .1)[0].r; CHECK(between > 60 && between < 250); CHECK(p.Moving());
    EQUAL(51, (int)shown(false, 1)[0].r); CHECK(!p.Moving());
}

TEST(TheRainbowMovesWithItsSpeed)
{
    // Seconds until the first light has gone through all colors once.
    auto round = [](int speed)
    {
        Background g; g.kind = Behind::Rainbow; g.brightness = 100; g.speed = speed;
        Picture p; auto s = Setup({ Button("A", White, { { Ram, { 0 } } }) }, g);
        Colours start = p.Step(s, Devices, {}, 0)[Ram].colours;
        CHECK(start[0] != start[1] && start[1] != start[3]);
        auto apart = [&](Rgb c) { return std::abs(c.r - start[0].r) + std::abs(c.g - start[0].g) + std::abs(c.b - start[0].b); };
        bool away = false;
        for(double t = .01; t < 100; t += .01) { int d = apart(p.Step(s, Devices, {}, .01)[Ram].colours[0]); away |= d > 300; if(away && d < 40) return t; }
        return 0.0;
    };
    double slow = round(10), fast = round(90);
    CHECK(fast > 0.5); CHECK(slow > 3 * fast);
}

TEST(StillPicturesAreKnownToBeStill)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 0 } } }), Dimmer("Up", 0, 100, 500, { { Ram, { 1 } } }) }, Solid(White));
    auto moving = [&](Inputs i, double t) { p.Step(s, Devices, i, t); return p.Moving(); };
    CHECK(!moving({}, .01)); CHECK(!moving({ { "A", 1 } }, .01)); CHECK(moving({}, .01)); CHECK(!moving({}, 1));
    CHECK(moving({ { "Up", 1 } }, .01)); CHECK(!moving({ { "Up", 1 } }, 1));
    s.background.kind = Behind::Rainbow; s.background.speed = 30; CHECK(moving({}, .01));
    Colours before = p.Step(s, Devices, {}, .01)[Ram].colours;
    s.background.speed = 0; CHECK(!moving({}, 1)); // the lowest speed stands still
    s.background.speed = 30; CHECK(!p.Step({}, Devices, {}, .01).size() && !p.Moving()); // nothing to show
}
