#pragma once
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include "OpenRGBStubs.h"
#include "ResourceManagerCallback.h"
#include "../src/Engine.h"

/// A device the way OpenRGB's window sees it: the plugin works on a local copy, and a service with a queue writes to the
/// hardware. The service accepts an update once the one before it is written, and then overwrites the local copy.
struct FakeDevice : DeviceStub
{
    struct Packet { int mode; std::vector<RGBColor> colors; }; // mode -1: colors only
    std::string name, location;
    double write_ms;
    bool silent = false, hidden = false, deleted = false;
    std::vector<std::string> modes{ "Direct", "Rainbow" };
    matrix_map_type matrix;
    std::vector<unsigned> zones;                    // number of lights in each; empty: one zone with all of them

    std::mutex data, signal;
    std::vector<RGBColor> colors;
    int active = 1;
    std::vector<std::pair<RGBControllerCallback, void*>> callbacks;

    std::deque<Packet> queue;
    std::vector<RGBColor> service_colors, shown;    // shown: what the hardware shows in Direct mode
    int service_mode = 1, updates = 0, mode_changes = 0;
    bool writing = false;
    double done_at = 0;
    size_t most_waiting = 0;
    std::vector<std::pair<double, std::vector<RGBColor>>> log;

    FakeDevice(std::string name, std::string location, int leds, double ms = 20) : name(name), location(location), write_ms(ms), colors(leds, 0x010101 * 9) { service_colors = colors; }

    void Alive(const char* what) { if(deleted) Tests::Fail("OpenRGB", 0, std::string("used after deletion: ") + what); }
    void Put(Packet p) { std::lock_guard<std::mutex> l(data); queue.push_back(p); most_waiting = std::max(most_waiting, queue.size()); }
    /// Another program changes the lights.
    void Foreign(int mode, RGBColor c) { Put({ mode, std::vector<RGBColor>(colors.size(), c) }); }

    void Tick(double now)
    {
        std::unique_lock<std::mutex> l(data);
        if(writing && now >= done_at) { writing = false; if(service_mode == 0) { shown = service_colors; log.push_back({ now, shown }); } }
        if(writing || queue.empty()) return;
        Packet p = queue.front(); queue.pop_front();
        if(p.mode >= 0) service_mode = p.mode;
        if(!p.colors.empty()) service_colors = p.colors;
        writing = true; done_at = now + write_ms;
        if(silent) return;
        colors = service_colors;
        if(p.mode >= 0) active = service_mode;
        l.unlock();
        Signal(p.mode >= 0 ? RGBCONTROLLER_UPDATE_REASON_UPDATEMODE : RGBCONTROLLER_UPDATE_REASON_UPDATELEDS);
    }
    void Signal(unsigned reason) { std::lock_guard<std::mutex> l(signal); for(auto& c : std::vector<std::pair<RGBControllerCallback, void*>>(callbacks)) c.first(c.second, reason, this); }

    std::string GetName() override { Alive("GetName"); return name; }
    std::string GetDisplayName() override { Alive("GetDisplayName"); return name; }
    std::string GetLocation() override { Alive("GetLocation"); return location; }
    bool GetHidden() override { Alive("GetHidden"); return hidden; }
    unsigned int GetLEDCount() override { Alive("GetLEDCount"); std::lock_guard<std::mutex> l(data); return (unsigned)colors.size(); }
    std::string GetLEDDisplayName(unsigned int i) override { Alive("GetLEDDisplayName"); return "Light " + std::to_string(i + 1); }
    unsigned int GetZoneCount() override { Alive("GetZoneCount"); return zones.empty() ? 1 : (unsigned)zones.size(); }
    zone_type GetZoneType(unsigned int) override { return matrix.map.empty() ? ZONE_TYPE_LINEAR : ZONE_TYPE_MATRIX; }
    unsigned int GetZoneLEDsCount(unsigned int z) override { return zones.empty() ? GetLEDCount() : zones[z]; }
    unsigned int GetZoneStartIndex(unsigned int z) override { unsigned n = 0; for(unsigned i = 0; i < z && i < zones.size(); i++) n += zones[i]; return n; }
    matrix_map_type GetZoneMatrixMap(unsigned int) override { return matrix; }
    unsigned int GetModeCount() override { Alive("GetModeCount"); return (unsigned)modes.size(); }
    std::string GetModeName(unsigned int i) override { Alive("GetModeName"); return modes[i]; }
    unsigned int GetModeColorMode(unsigned int i) override { return modes[i] == "Rainbow" ? MODE_COLORS_NONE : MODE_COLORS_PER_LED; }
    int GetActiveMode() override { Alive("GetActiveMode"); std::lock_guard<std::mutex> l(data); return active; }
    void SetActiveMode(int m) override { Alive("SetActiveMode"); { std::lock_guard<std::mutex> l(data); active = m; mode_changes++; } Put({ m, {} }); }
    RGBColor GetColor(unsigned int i) override { Alive("GetColor"); std::lock_guard<std::mutex> l(data); return i < colors.size() ? colors[i] : 0; }
    void SetColor(unsigned int i, RGBColor c) override { Alive("SetColor"); std::lock_guard<std::mutex> l(data); if(i < colors.size()) colors[i] = c; }
    void UpdateLEDs() override { Alive("UpdateLEDs"); std::vector<RGBColor> c; { std::lock_guard<std::mutex> l(data); c = colors; updates++; } Put({ -1, c }); }
    void RegisterUpdateCallback(RGBControllerCallback c, void* arg) override { Alive("RegisterUpdateCallback"); std::lock_guard<std::mutex> l(signal); callbacks.push_back({ c, arg }); }
    void UnregisterUpdateCallback(void* arg) override { Alive("UnregisterUpdateCallback"); std::lock_guard<std::mutex> l(signal); for(size_t i = callbacks.size(); i-- > 0;) if(callbacks[i].second == arg) callbacks.erase(callbacks.begin() + i); }
};
using Device = std::shared_ptr<FakeDevice>;

struct FakeOpenRGB : ApiStub
{
    std::mutex gate;
    std::vector<Device> list, gone; // deleted ones are kept, to notice when they are used
    std::filesystem::path folder;

    std::vector<RGBControllerInterface*> GetRGBControllers() override { std::lock_guard<std::mutex> l(gate); std::vector<RGBControllerInterface*> r; for(auto& d : list) r.push_back(d.get()); return r; }
    filesystem::path GetConfigurationDirectory() override { return folder; }
    void LogEntry(const char*, int, unsigned int, const char*, ...) override {}

    Device Add(std::string name, std::string location, int leds, double ms = 20) { std::lock_guard<std::mutex> l(gate); list.push_back(std::make_shared<FakeDevice>(name, location, leds, ms)); return list.back(); }
    void Tick(double now) { std::vector<Device> l; { std::lock_guard<std::mutex> g(gate); l = list; } for(auto& d : l) d->Tick(now); }

    /// Replaces all entries, in the order OpenRGB does it. What the devices show stays.
    void Rescan(std::function<void(unsigned)> tell, std::function<void()> between = [] {})
    {
        tell(RESOURCEMANAGER_UPDATE_REASON_DETECTION_STARTED);
        std::vector<Device> old;
        { std::lock_guard<std::mutex> l(gate); old.swap(list); }
        tell(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED);
        for(auto& d : old) d->deleted = true;
        gone.insert(gone.end(), old.begin(), old.end());
        between();
        for(auto& d : old)
        {
            Device n = Add(d->name, d->location, (int)d->colors.size(), d->write_ms);
            n->modes = d->modes; n->silent = d->silent; n->shown = d->shown; n->active = n->service_mode = d->service_mode; n->colors = n->service_colors = d->service_colors;
            tell(RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED);
            between();
        }
        tell(RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE);
    }
};

struct FakePads : PadSource
{
    std::mutex gate;
    std::vector<PadState> all;
    std::string used;
    PressMemory memory;
    Pressed last;
    std::function<void()> change = [] {};

    void Connect(std::string id, std::string name, PadKind kind) { std::lock_guard<std::mutex> l(gate); all.push_back({ id, name, kind, {} }); if(used.empty()) used = id; }
    void Disconnect(std::string id) { std::lock_guard<std::mutex> l(gate); for(size_t i = all.size(); i-- > 0;) if(all[i].id == id) all.erase(all.begin() + i); if(used == id) { used = all.empty() ? "" : all[0].id; memory.Clear(); } }
    void Set(std::string id, Inputs i)
    {
        { std::lock_guard<std::mutex> l(gate);
        for(auto& p : all) if(p.id == id) for(auto& x : i) { if(x.second > .5 && p.inputs[x.first] <= .5) { last = { last.count + 1, id, x.first }; if(used != id) { used = id; memory.Clear(); } } p.inputs[x.first] = x.second; if(used == id) memory.Add(p.inputs); } }
        change();
    }
    std::vector<PadState> All() override { std::lock_guard<std::mutex> l(gate); return all; }
    PadState Used() override { std::lock_guard<std::mutex> l(gate); for(auto& p : all) if(p.id == used) return p; return {}; }
    Inputs Take() override { std::lock_guard<std::mutex> l(gate); return memory.Take(); }
    Pressed LastPress() override { std::lock_guard<std::mutex> l(gate); return last; }
    void OnChange(std::function<void()> f) override { change = f; }
};
