#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "Pads.h"

/// One game controller read directly: numbered buttons and the direction pad. Being unplugged just ends the reading.
/// Not through Windows' older joystick interface (winmm): it can bring down the whole program when one is unplugged.
class HidPad
{
public:
    struct Found { std::wstring path; std::string id; bool xbox_style; };
    /// Every connected game controller. Windows marks the ones XInput also handles with IG_ in their path.
    static std::vector<Found> Find();
    /// Null when it cannot be opened, for example because it is just being unplugged.
    static std::unique_ptr<HidPad> Open(const std::wstring& path);
    ~HidPad();

    const std::wstring& Path() const { return path; }
    /// False once the controller is gone. changed tells whether there was a new reading since the last call.
    bool Read(Inputs& inputs, bool& changed);

private:
    HidPad() = default;
    void Loop();

    std::wstring path;
    void* file = nullptr;
    void* stop = nullptr;
    void* layout = nullptr;
    unsigned report_size = 0, most_buttons = 0;
    long hat_min = 0, hat_max = 0;
    std::mutex gate;
    PressMemory memory;     // short taps between two calls
    bool gone = false, fresh = true;
    std::thread thread;
};
