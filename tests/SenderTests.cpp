#include "Test.h"
#include "../src/Sender.h"
#include <deque>

namespace
{
Colours One(int r) { return { Rgb{ (uint8_t)r, 0, 0 } }; }

/// Adds a device that has shown its first picture (0) and been timed. Uses the time before 0.
void AddTimed(Sender& s, std::string id, std::string bus)
{
    s.Add(id, bus);
    s.Want(id, One(0), false);
    int sent = 0;
    for(double now = -5000; now < -4000; now += 20) for(auto& x : s.Due(now)) { s.Reported(x.id, x.colours, now + 1); sent++; }
    EQUAL(3, sent);
}

/// Behaves like OpenRGB's service with one device behind it: accepts an update once the previous one is written.
struct SlowDevice
{
    Sender& sender; std::string id; double writes_ms; double* bus_free;
    double own = 0;
    struct Waiting { Colours colours; };
    std::deque<Waiting> queue;
    Colours accepted, written; double done_at = -1; size_t most_waiting = 0;
    std::vector<std::pair<double, Colours>> log;
    SlowDevice(Sender& s, std::string id, double ms, double* bus = nullptr) : sender(s), id(id), writes_ms(ms), bus_free(bus ? bus : &own) {}
    void Put(const Colours& c) { queue.push_back({ c }); most_waiting = std::max(most_waiting, queue.size()); }
    void Tick(double now)
    {
        if(done_at >= 0 && now >= done_at) { written = accepted; log.push_back({ now, written }); done_at = -1; }
        if(done_at < 0 && !queue.empty())
        {
            accepted = queue.front().colours; queue.pop_front();
            done_at = std::max(now, *bus_free) + writes_ms; *bus_free = done_at;
            sender.Reported(id, accepted, now);
        }
    }
};
}

TEST(OnlyOneUpdateIsUnderWay)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false);
    EQUAL(1u, s.Due(0).size());
    s.Want("a", One(2), true);
    EQUAL(0u, s.Due(100).size());
    CHECK(!s.Quiet("a"));
    s.Reported("a", One(1), 100);
    EQUAL(1u, s.Due(101).size());
}

TEST(OnlyTheNewestPictureIsSent)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false); s.Due(0);
    for(int i = 2; i < 10; i++) s.Want("a", One(i), false);
    s.Reported("a", One(1), 5);
    auto due = s.Due(200);
    EQUAL(1u, due.size());
    EQUAL(9, (int)due[0].colours[0].r);
}

TEST(TheSamePictureIsNotSentTwice)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false); s.Due(0); s.Reported("a", One(1), 1);
    s.Want("a", One(1), true);
    EQUAL(0u, s.Due(500).size());
}

TEST(SilentDevicesContinueAfter250Ms)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false); s.Due(0);
    s.Want("a", One(2), false);
    EQUAL(0u, s.Due(249).size());
    EQUAL(1u, s.Due(250).size());
}

TEST(SlowDevicesGetFewerPicturesInsteadOfLaggingBehind)
{
    for(double ms : { 5.0, 25.0, 60.0, 150.0 })
    {
        Sender s; s.Add("a", "a"); SlowDevice d(s, "a", ms);
        double pressed_at = -1, worst = 0; int presses = 0;
        for(int now = 0; now < 20000; now++)
        {
            bool held = now % 700 >= 400; // a press every 700 ms over a background that changes all the time
            if(now % 700 == 400) { pressed_at = now; presses++; }
            Rgb c{ (uint8_t)(now / 4 % 200), (uint8_t)(held ? 255 : 0), 0 };
            if(now % 4 == 0) s.Want("a", { c }, now % 700 == 400);
            for(auto& x : s.Due(now)) d.Put(x.colours);
            d.Tick(now);
            if(pressed_at >= 0 && !d.written.empty() && d.written[0].g == 255) { worst = std::max(worst, now - pressed_at); pressed_at = -1; }
        }
        EQUAL(28, presses);
        CHECK(d.most_waiting <= 1);
        if(worst > 2 * ms + 10) Tests::Fail(__FILE__, __LINE__, "a press took " + std::to_string(worst) + " ms on a device that needs " + std::to_string(ms));
        double share = d.log.size() * std::max(ms, Sender::ShortestMs) / 20000;
        if(share < 0.7) Tests::Fail(__FILE__, __LINE__, "only " + std::to_string(share) + " of the possible pictures at " + std::to_string(ms) + " ms");
    }
}

TEST(DevicesOnOneConnectionTakeTurns)
{
    Sender s; double bus = 0; std::vector<SlowDevice> d;
    for(int i = 0; i < 4; i++) { s.Add(std::to_string(i), "ram"); d.emplace_back(s, std::to_string(i), 24, &bus); }
    double pressed_at = -1, worst = 0;
    for(int now = 0; now < 20000; now++)
    {
        bool held = now % 700 >= 400;
        if(now % 700 == 400) pressed_at = now;
        if(now % 4 == 0) for(int i = 0; i < 4; i++) s.Want(std::to_string(i), { Rgb{ (uint8_t)(now / 4 % 200), (uint8_t)(held && i == 2 ? 255 : 0), 0 } }, now % 700 == 400 && i == 2);
        for(auto& x : s.Due(now)) d[std::stoi(x.id)].Put(x.colours);
        for(auto& x : d) x.Tick(now);
        if(pressed_at >= 0 && !d[2].written.empty() && d[2].written[0].g == 255) { worst = std::max(worst, now - pressed_at); pressed_at = -1; }
    }
    if(worst > 60) Tests::Fail(__FILE__, __LINE__, "a press on one of four took " + std::to_string(worst) + " ms");
    size_t fewest = 1000000, most = 0;
    for(auto& x : d) { fewest = std::min(fewest, x.log.size()); most = std::max(most, x.log.size()); }
    CHECK(fewest > 100);
    CHECK(most - fewest < most / 3);
}

TEST(ANewPressGoesFirst)
{
    Sender s; AddTimed(s, "a", "ram"); AddTimed(s, "b", "ram"); AddTimed(s, "c", "ram");
    s.Want("a", One(1), false); s.Want("b", One(1), false); s.Want("c", One(1), true);
    auto due = s.Due(0);
    EQUAL(std::string("c"), due[0].id);
    EQUAL(1u, due.size());
}

TEST(ChangedColoursAreSentAgainAtMostThreeTimes)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false);
    int sent = 0;
    for(int now = 0; now < 1000; now += 10) { auto due = s.Due(now); sent += (int)due.size(); if(!due.empty()) s.Reported("a", One(77), now + 1); }
    EQUAL(4, sent);
    CHECK(s.Disturbed("a"));
    s.Want("a", One(2), false); // a new picture is still sent
    EQUAL(1u, s.Due(1100).size());
    s.Reported("a", One(2), 1101);
    CHECK(s.Disturbed("a")); // one that gets through does not mean it is over
}

TEST(AfterAnotherProgramStopsTheColoursAreRepaired)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false);
    int sent = 0, last = 0;
    for(int now = 0; now < 20000; now += 10)
    {
        for(auto& x : s.Due(now)) { s.Reported("a", x.colours, now + 1); sent++; last = now; }
        if(now < 3000 && now % 50 == 0) s.Reported("a", One(100), now + 2);
    }
    EQUAL(5, sent); // the picture, three repeats, and one when it is quiet
    NEAR_TO(8000, last, 100);
    CHECK(!s.Disturbed("a"));
}

TEST(AForeignChangeIsRepaired)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false); s.Due(0); s.Reported("a", One(1), 1);
    s.Reported("a", One(50), 1000); // not ours: nothing was under way
    EQUAL(1u, s.Due(1001).size());
}

TEST(AfterAChangeOfModeThePictureIsSentAgain)
{
    Sender s; AddTimed(s, "a", "a");
    s.Want("a", One(1), false); s.Due(0); s.Reported("a", One(1), 1);
    s.Hold("a", 100);
    EQUAL(0u, s.Due(110).size());
    s.Reported("a", One(9), 115);
    EQUAL(1u, s.Due(200).size());
}

TEST(ATapEndsDark)
{
    for(int length = 1; length < 60; length++)
    {
        Sender s; s.Add("a", "a"); SlowDevice d(s, "a", 25);
        for(int now = 0; now < 600; now++)
        {
            bool held = now >= 100 && now < 100 + length;
            s.Want("a", One(held ? 255 : 0), now == 100);
            for(auto& x : s.Due(now)) d.Put(x.colours);
            d.Tick(now);
        }
        EQUAL(0, (int)d.written[0].r);
        bool seen = false; for(auto& l : d.log) seen |= l.second[0].r == 255;
        CHECK(seen);
    }
}

TEST(ANewDeviceIsTimedAlone)
{
    Sender s; double bus = 0; std::vector<SlowDevice> d;
    for(int i = 0; i < 4; i++) { s.Add(std::to_string(i), "ram"); d.emplace_back(s, std::to_string(i), 40, &bus); s.Want(std::to_string(i), One(5), false); }
    int now = 0;
    for(; now < 2000; now++)
    {
        for(auto& x : s.Due(now)) d[std::stoi(x.id)].Put(x.colours);
        for(auto& x : d) x.Tick(now);
        bool all = true; for(auto& x : d) all &= !x.written.empty();
        if(all) break;
    }
    CHECK(now < 500); // all of them show something soon
    for(auto& x : d) CHECK(x.most_waiting <= 1);
}

TEST(NothingIsSentWhileNothingChanges)
{
    Sender s; s.Add("a", "a"); SlowDevice d(s, "a", 20); int sent = 0;
    for(int now = 0; now < 10000; now++) { s.Want("a", One(3), false); for(auto& x : s.Due(now)) { d.Put(x.colours); sent++; } d.Tick(now); }
    EQUAL(3, sent); // the picture, and two more to time the device
}

TEST(ADroppedPictureIsNotSent)
{
    Sender s; AddTimed(s, "a", "a");
    CHECK(!s.Waiting());
    s.Want("a", One(1), true); CHECK(s.Waiting()); s.Drop("a"); CHECK(!s.Waiting());
    EQUAL(0u, s.Due(1000).size());
    s.Want("a", One(2), false); EQUAL(1u, s.Due(1001).size()); CHECK(s.Waiting());
    s.Reported("a", One(2), 1002); CHECK(!s.Waiting());
}
