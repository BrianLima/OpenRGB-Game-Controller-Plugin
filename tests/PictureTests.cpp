#include "Test.h"
#include "../src/Picture.h"
#include <cstdlib>

namespace
{
const DeviceId Ram{ "RAM", "1" }, Mouse{ "Mouse", "2" }, Fan{ "Fan", "3" };
const std::vector<DeviceLayout> Devices{ { Ram, { 0, .25, .5, .75 } }, { Mouse, { 0, .5 } }, { Fan, { 0 } } };
const Rgb Red{ 255, 0, 0 }, Green{ 0, 255, 0 }, Blue{ 0, 0, 255 }, White{ 255, 255, 255 }, Black{};

ButtonLight Button(std::string input, Rgb c, Lights l) { ButtonLight b; b.input = input; b.colour = c; b.lights = l; return b; }
ButtonLight Dimmer(std::string input, int released, int pressed, int ms, Lights l) { ButtonLight b; b.input = input; b.action = Action::Brightness; b.released = released; b.pressed = pressed; b.transition_ms = ms; b.lights = l; return b; }
ControllerSetup Setup(std::vector<ButtonLight> b, Background g = {}) { ControllerSetup s; s.buttons = b; s.background = g; return s; }
const DeviceId Strip{ "Strip", "4" };
/// A device with strips of these lengths.
DeviceLayout Strips(std::vector<int> lengths) { DeviceLayout d{ Strip, {}, {} }; for(int s = 0; s < (int)lengths.size(); s++) for(int i = 0; i < lengths[s]; i++) { d.x.push_back((double)i / lengths[s]); d.part.push_back(s); } return d; }
Lights On(int from, int to) { std::vector<int> n; for(int i = from; i <= to; i++) n.push_back(i); return { { Strip, n } }; }
/// One letter for each light.
std::string Letters(const Colours& all) { std::string s; for(Rgb c : all) s += c == Red ? 'R' : c == Green ? 'G' : c == Blue ? 'B' : c == Black ? '.' : '?'; return s; }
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

TEST(WithOneGroupTheColourPressedLastWins)
{
    Picture p; auto s = Setup({ Button("A", Red, { { Ram, { 0 } } }), Button("B", Green, { { Ram, { 0 } } }) }); s.groups = 1;
    p.Step(s, Devices, { { "B", 1 } }, .01);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, .01)[Ram].colours[0] == Red);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, 5)[Ram].colours[0] == Red);
    p.Step(s, Devices, { { "B", 1 } }, 1);
    CHECK(p.Step(s, Devices, { { "B", 1 } }, 1)[Ram].colours[0] == Green); // still held
    p.Step(s, Devices, { { "A", 1 } }, 1);
    CHECK(p.Step(s, Devices, { { "A", 1 }, { "B", 1 } }, .01)[Ram].colours[0] == Green);
}

TEST(ColoursHeldTogetherAlternateInGroups)
{
    auto held = [](int groups, int lights, std::vector<Inputs> steps)
    {
        Picture p; auto s = Setup({ Button("A", Red, On(0, 11)), Button("B", Green, On(0, 11)), Button("C", Blue, On(0, 11)) }); s.groups = groups;
        Colours last; for(auto& i : steps) last = p.Step(s, { Strips({ lights }) }, i, .004)[Strip].colours; return Letters(last);
    };
    const Inputs a{ { "A", 1 } }, b{ { "B", 1 } }, ab{ { "A", 1 }, { "B", 1 } }, abc{ { "A", 1 }, { "B", 1 }, { "C", 1 } };
    EQUAL(std::string("RRRRRRRRRRRR"), held(4, 12, { a }));
    EQUAL(std::string("RRRGGGRRRGGG"), held(4, 12, { ab })); EQUAL(std::string("RRRGGGRRRGGG"), held(4, 12, { a, ab })); EQUAL(std::string("RRRGGGRRRGGG"), held(4, 12, { b, ab })); // whoever was first
    EQUAL(std::string("RRGGRRGGRRGG"), held(6, 12, { ab })); EQUAL(std::string("RGRGRGRGRGRG"), held(30, 12, { ab })); EQUAL(std::string("RRRGGGRR"), held(3, 8, { ab }));
    EQUAL(std::string("RRRRGGGGBBBB"), held(3, 12, { abc })); EQUAL(std::string("RRGGBBRRGGBB"), held(6, 12, { abc }));
    EQUAL(std::string("GGGGGGBBBBBB"), held(2, 12, { a, ab, abc })); EQUAL(std::string("BBBBBBBBBBBB"), held(1, 12, { a, ab, abc })); // too few groups: the newest ones
}

TEST(EveryStripIsDividedOnItsOwn)
{
    Picture p; auto s = Setup({ Button("A", Red, On(0, 15)), Button("B", Green, On(0, 15)) }); s.groups = 2;
    p.Step(s, { Strips({ 6, 6, 3, 1 }) }, { { "A", 1 } }, .004);
    EQUAL(std::string("RRRGGG" "RRRGGG" "RRG" "G"), Letters(p.Step(s, { Strips({ 6, 6, 3, 1 }) }, { { "A", 1 }, { "B", 1 } }, .004)[Strip].colours)); // a single light shows the newest
}

TEST(OnlySharedLightsAreDivided)
{
    auto held = [](int groups) { Picture p; auto s = Setup({ Button("A", Red, On(0, 7)), Button("B", Green, On(4, 11)) }); s.groups = groups; return Letters(p.Step(s, { Strips({ 13 }) }, { { "A", 1 }, { "B", 1 } }, .004)[Strip].colours); };
    EQUAL(std::string("RRRR" "RRGG" "GGGG" "."), held(2)); EQUAL(std::string("RRRR" "RGRG" "GGGG" "."), held(4));
}

TEST(AReleasedColourMakesRoomForTheOthers)
{
    Picture p; auto s = Setup({ Button("A", Red, On(0, 3)), Button("B", Green, On(0, 3)), Dimmer("Up", 100, 100, 0, On(0, 3)) }); s.groups = 2;
    auto step = [&](Inputs i, double t) { return p.Step(s, { Strips({ 4 }) }, i, t)[Strip].colours; };
    step({ { "A", 1 } }, 1); EQUAL(std::string("RRGG"), Letters(step({ { "A", 1 }, { "B", 1 } }, .004)));
    Colours f = step({ { "A", 1 }, { "Up", 1 } }, .06); CHECK(f[0] == Red && f[1] == Red); CHECK((f[2] == Rgb{ 128, 128, 0 })); // a strum meanwhile does not matter
    EQUAL(std::string("RRRR"), Letters(step({ { "A", 1 } }, .07)));
    step({ { "A", 1 }, { "B", 1 } }, .004); f = step({ { "A", 1 } }, .004); CHECK(f[0] == Red && f[3].g > 200); // not even the shortest tap is lost
}

TEST(NotesPlayedOneAfterAnotherAreNotMixed)
{
    for(int gap = 0; gap < 3; gap++)
    {
        Picture p; auto s = Setup({ Button("A", Red, On(0, 5)), Button("B", Green, On(0, 5)) }); s.groups = 6;
        auto step = [&](Inputs i) { return p.Step(s, { Strips({ 6 }) }, i, .004)[Strip].colours; };
        step({ { "A", 1 } }); for(int i = 0; i < gap; i++) step({});
        EQUAL(std::string("GGGGGG"), Letters(step({ { "B", 1 } })));
        for(int i = 0; i < 10; i++) { Colours f = step({}); CHECK(f == Colours(6, f[0]) && f[0].g > f[0].r); } // the older one does not come back
        EQUAL(std::string("RGRGRG"), Letters(step({ { "A", 1 }, { "B", 1 } })));
    }
}

TEST(AHalfPressedTriggerTintsItsGroups)
{
    Picture p; auto s = Setup({ Button("LT", Red, On(0, 3)), Button("B", Green, On(0, 3)) }); s.groups = 2;
    CHECK((p.Step(s, { Strips({ 4 }) }, { { "LT", .5 }, { "B", 1 } }, .004)[Strip].colours == Colours{ { 128, 128, 0 }, { 128, 128, 0 }, Green, Green }));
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

TEST(WithoutAControllerBrightnessButtonsDoNotDarkenTheBackground)
{
    Picture p; auto s = Setup({ Dimmer("Up", 50, 100, 100, { { Ram, { 0 } } }), Button("A", Red, { { Ram, { 1 } } }) }, Solid(White, 40));
    auto shown = [&](bool resting, double t) { return p.Step(s, Devices, {}, t, resting)[Ram].colours; };
    CHECK((shown(false, 1) == Colours{ { 51, 51, 51 }, { 102, 102, 102 }, { 102, 102, 102 }, { 102, 102, 102 } }));
    int between = shown(true, .1)[0].r; CHECK(between > 55 && between < 98); CHECK(p.Moving()); // not a jump
    CHECK((shown(true, 1) == Colours(4, { 102, 102, 102 }))); CHECK(!p.Moving()); // the brightness of the background itself stays
    between = shown(false, .1)[0].r; CHECK(between > 55 && between < 98); CHECK(p.Moving());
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
