#pragma once
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include "OpenRGBPluginInterface.h"
#include "Picture.h"
#include "Sender.h"

/// How the tab draws a device: rows of light numbers, -1 where there is none.
struct DeviceView
{
    DeviceId id;
    std::string label;
    std::vector<std::string> names;         // of the lights
    std::vector<std::vector<int>> rows;
};

/// OpenRGB's devices. Takes them over, gives them back, and never touches one that OpenRGB is about to delete.
/// All calls belong to the engine's thread, except where noted. Times are in milliseconds.
class Devices
{
public:
    Devices(OpenRGBPluginAPIInterface* api, std::function<void()> wake) : api(api), wake(std::move(wake)) {}
    ~Devices() { Release(false); }

    /// Lets go of all devices at once. Any thread; OpenRGB deletes them as soon as this returns.
    void Release(bool scanning);
    /// A scan has ended. Any thread.
    void ScanEnded();
    /// Changes whenever the list does.
    int Version() const { return version; }

    /// Picks up new devices and reports from OpenRGB.
    void Update(double now);
    const std::vector<DeviceLayout>& Layouts() const { return layouts; }
    const std::vector<DeviceView>& Views() const { return views; }
    /// Devices that cannot show single colors at once, and are left out.
    int LeftOut() const { return left_out; }

    /// Takes over exactly these, and starts giving back the others.
    void Follow(const std::set<DeviceId>& wanted, double now);
    void Show(const DeviceId& id, const Frame& frame);
    /// Sends what is due and moves on with giving back.
    void Send(double now);
    /// Something else keeps changing the lights of these.
    std::vector<DeviceId> Disturbed() const;
    bool AnyTaken() const { return !taken.empty(); }
    /// Something is on its way or waiting for its turn.
    bool Busy() const { return sender.Waiting() || returning; }

    static constexpr double SettleMs = 100, LongestScanMs = 30000, TryAgainMs = 10000;

private:
    struct Hook { Devices* owner; DeviceId id; };
    struct Entry { RGBControllerInterface* device; int direct; unsigned count; std::string bus; std::unique_ptr<Hook> hook; };
    struct Report { DeviceId id; unsigned reason; };
    enum class Phase { Ours, Settling, Restoring, Checking };
    struct Taken
    {
        int mode = 0;                   // what it showed before
        Colours colours;
        Phase phase = Phase::Ours;
        std::deque<Colours> recent;     // what we sent lately: other reports are somebody else's changes
        std::deque<int> own_modes;      // changes of mode of ours that have not been reported yet
        int repeats = 0;                // changes of mode by others, undone in a row
        double given_up_at = -1;
    };

    static void OnUpdate(void* hook, unsigned reason, void* device);
    void Refresh(double now);
    void Process(const Report& r, double now);
    Colours Read(Entry& e);
    void Write(Entry& e, const Colours& c);
    void SetMode(const DeviceId& id, Entry& e, Taken& t, int mode, double now);
    static std::string Key(const DeviceId& id) { return id.name + "\n" + id.location; }

    OpenRGBPluginAPIInterface* api;
    std::function<void()> wake;

    std::mutex gate;                    // held while devices are used, so they cannot be deleted meanwhile
    std::map<DeviceId, Entry> entries;
    int generation = 0;
    bool stale = true, scanning = false;
    double stale_since = -1e9;          // -1: from now on

    std::mutex report_gate;             // only for the list, because OpenRGB holds locks of its own when reporting
    std::vector<Report> reports;

    std::map<DeviceId, Taken> taken;
    std::map<std::string, DeviceId> by_key;
    std::vector<DeviceLayout> layouts;
    std::vector<DeviceView> views;
    int left_out = 0;
    std::atomic<int> version{0};
    bool returning = false;
    Sender sender;
};
