#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include "Pads.h"
#include "Pause.h"

/// Watches every connected game controller on its own thread, also while a game has the focus.
/// Xbox-style ones are read through XInput, which knows guitars and drums; all others are read directly.
class PadReader : public PadSource
{
public:
    PadReader();
    ~PadReader() override;
    std::vector<PadState> All() override;
    PadState Used() override;
    Inputs Take() override;
    Pressed LastPress() override;
    void OnChange(std::function<void()> f) override;

private:
    struct Pad;
    void Loop();
    /// True when it should be repeated soon, because Windows has not listed a controller yet that XInput already knows.
    bool Scan(std::vector<std::unique_ptr<Pad>>& pads, std::set<int>& unlisted);

    std::mutex gate;
    std::function<void()> changed;
    std::vector<PadState> all;
    PadState used;
    PressMemory presses;
    Pressed last;
    Pause pause;
    std::atomic<bool> stopping{false};
    std::thread thread;
};
