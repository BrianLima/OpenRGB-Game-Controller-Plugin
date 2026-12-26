#include "Test.h"
#include "../src/HidPad.h"
#include "../src/PadReader.h"

/// Runs with whatever is connected, also with nothing: it must start, answer and stop quickly.
TEST(TheReaderStartsAndStops)
{
    for(int i = 0; i < 3; i++)
    {
        int changes = 0; double start = Pause::Now();
        { PadReader r; r.OnChange([&] { changes++; }); Pause().Wait(60); for(auto& p : r.All()) { CHECK(!p.id.empty()); CHECK(!p.name.empty()); } r.Take(); }
        if(Pause::Now() - start > 1500) Tests::Fail(__FILE__, __LINE__, "took " + std::to_string(Pause::Now() - start) + " ms");
    }
}

TEST(WaitsAreShortAndCanBeEnded)
{
    Pause p; double start = Pause::Now();
    for(int i = 0; i < 50; i++) p.Wait(4);
    NEAR_TO(4.5, (Pause::Now() - start) / 50, 1.5);
    start = Pause::Now(); p.Wake(); p.Wait(1000); CHECK(Pause::Now() - start < 100);
}
