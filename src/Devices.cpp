#include "Devices.h"
#include <algorithm>

void Devices::OnUpdate(void* hook, unsigned reason, void*)
{
    // OpenRGB holds locks while calling this, so it only leaves a note.
    Hook* h = (Hook*)hook;
    { std::lock_guard<std::mutex> lock(h->owner->report_gate); h->owner->reports.push_back({ h->id, reason }); }
    h->owner->wake();
}

void Devices::Release(bool scan)
{
    {
        std::lock_guard<std::mutex> lock(gate);
        for(auto& e : entries) e.second.device->UnregisterUpdateCallback(e.second.hook.get());
        entries.clear();
        generation++;
        stale = true;
        stale_since = -1;
        if(scan) scanning = true;
    }
    wake();
}

void Devices::ScanEnded()
{
    { std::lock_guard<std::mutex> lock(gate); scanning = false; stale = true; stale_since = -1; }
    wake();
}

void Devices::Update(double now)
{
    bool refresh;
    {
        std::lock_guard<std::mutex> lock(gate);
        if(stale && stale_since == -1) stale_since = now;
        refresh = stale && now - stale_since >= (scanning ? LongestScanMs : SettleMs);
    }
    if(refresh) Refresh(now);

    std::vector<Report> list;
    { std::lock_guard<std::mutex> lock(report_gate); list.swap(reports); }
    if(list.empty()) return;
    std::lock_guard<std::mutex> lock(gate);
    for(const Report& r : list) Process(r, now);
}

void Devices::Refresh(double now)
{
    int seen;
    { std::lock_guard<std::mutex> lock(gate); seen = generation; }
    std::vector<RGBControllerInterface*> all = api->GetRGBControllers(); // not under the lock: OpenRGB may be waiting for it
    std::lock_guard<std::mutex> lock(gate);
    if(seen != generation) return; // the list has changed since, and some of these may be gone
    stale = scanning = false;
    for(auto& e : entries) e.second.device->UnregisterUpdateCallback(e.second.hook.get());
    entries.clear();
    layouts.clear();
    views.clear();
    sender.Clear();
    by_key.clear();
    left_out = 0;

    for(RGBControllerInterface* c : all)
    {
        if(c->GetHidden() || c->GetLEDCount() == 0) continue;
        int direct = -1;
        for(unsigned i = 0; i < c->GetModeCount() && direct < 0; i++) if(c->GetModeName(i) == "Direct") direct = (int)i;
        if(direct < 0) { left_out++; continue; }

        DeviceId id{ CleanText(c->GetName()), CleanText(c->GetLocation()) };
        for(int n = 2; entries.count(id); n++) id.location = CleanText(c->GetLocation()) + " #" + std::to_string(n);
        unsigned count = c->GetLEDCount();
        DeviceView view{ id, CleanText(c->GetDisplayName()) };
        for(unsigned i = 0; i < count; i++) view.names.push_back(CleanText(c->GetLEDDisplayName(i)));

        std::vector<bool> placed(count);
        auto place = [&](unsigned light) { if(light >= count || placed[light]) return -1; placed[light] = true; return (int)light; };
        std::vector<int> strips; // the zone each row belongs to, or the first one of a row of singles
        bool singles = false; // the last row consists of zones with one light each
        for(unsigned z = 0; z < c->GetZoneCount(); z++)
        {
            unsigned start = c->GetZoneStartIndex(z), leds = c->GetZoneLEDsCount(z);
            matrix_map_type m = c->GetZoneMatrixMap(z);
            if(m.width > 0 && m.map.size() >= (size_t)m.width * m.height)
                for(unsigned y = 0; y < m.height; y++)
                {
                    std::vector<int> row;
                    for(unsigned x = 0; x < m.width; x++) { unsigned n = m.map[y * m.width + x]; row.push_back(n < leds ? place(start + n) : -1); }
                    view.rows.push_back(row);
                    strips.push_back((int)z);
                }
            std::vector<int> row;
            for(unsigned n = 0; n < leds; n++) { int light = place(start + n); if(light >= 0) row.push_back(light); }
            if(row.empty()) { singles &= leds == 0; continue; }
            if(leds == 1 && singles) view.rows.back().push_back(row[0]);
            else { view.rows.push_back(row); strips.push_back((int)z); }
            singles = leds == 1;
        }
        std::vector<int> rest;
        for(unsigned n = 0; n < count; n++) { int light = place(n); if(light >= 0) rest.push_back(light); }
        if(!rest.empty()) { view.rows.push_back(rest); strips.push_back(-1); }

        DeviceLayout layout{ id, std::vector<double>(count), std::vector<int>(count) };
        for(size_t y = 0; y < view.rows.size(); y++)
            for(size_t x = 0; x < view.rows[y].size(); x++)
                if(int n = view.rows[y][x]; n >= 0) { layout.x[n] = (double)x / view.rows[y].size(); layout.part[n] = strips[y]; }

        // Devices on one I2C connection share it: "I2C: <connection>, address 0x71".
        size_t address = id.location.rfind(", address");
        std::string bus = id.location.compare(0, 4, "I2C:") == 0 && address != std::string::npos ? id.location.substr(0, address) : Key(id);
        Entry e{ c, direct, count, bus, std::make_unique<Hook>(Hook{ this, id }) };
        c->RegisterUpdateCallback(OnUpdate, e.hook.get());
        entries.emplace(id, std::move(e));
        by_key[Key(id)] = id;
        views.push_back(view);
        layouts.push_back(layout);
    }

    std::map<std::string, int> total, number;
    for(auto& v : views) total[v.label]++;
    for(auto& v : views) if(total[v.label] > 1) { int n = ++number[v.label]; v.label += " " + std::to_string(n); }
    version++;

    // A scan may have reset what the devices show.
    for(auto& t : taken)
    {
        auto e = entries.find(t.first);
        t.second.recent.clear();
        t.second.own_modes.clear();
        if(e == entries.end()) continue;
        sender.Add(Key(t.first), e->second.bus);
        if(t.second.phase == Phase::Ours) SetMode(t.first, e->second, t.second, e->second.direct, now);
        else t.second.phase = Phase::Settling;
    }
}

Colours Devices::Read(Entry& e)
{
    Colours c(e.count);
    for(unsigned i = 0; i < e.count; i++) { RGBColor v = e.device->GetColor(i); c[i] = { (uint8_t)RGBGetRValue(v), (uint8_t)RGBGetGValue(v), (uint8_t)RGBGetBValue(v) }; }
    return c;
}

void Devices::Write(Entry& e, const Colours& c)
{
    for(unsigned i = 0; i < e.count && i < c.size(); i++) e.device->SetColor(i, ToRGBColor(c[i].r, c[i].g, c[i].b));
    e.device->UpdateLEDs();
}

void Devices::SetMode(const DeviceId& id, Entry& e, Taken& t, int mode, double now)
{
    // OpenRGB's copy still tells the old mode while a change of ours is on its way.
    if((t.own_modes.empty() ? e.device->GetActiveMode() : t.own_modes.back()) == mode) return;
    e.device->SetActiveMode(mode);
    t.own_modes.push_back(mode);
    sender.Hold(Key(id), now);
}

void Devices::Follow(const std::set<DeviceId>& wanted, double now)
{
    std::lock_guard<std::mutex> lock(gate);
    for(const DeviceId& id : wanted)
    {
        auto e = entries.find(id);
        if(e == entries.end()) continue;
        auto t = taken.find(id);
        if(t == taken.end())
        {
            t = taken.emplace(id, Taken()).first;
            t->second.mode = e->second.device->GetActiveMode();
            t->second.colours = Read(e->second);
            sender.Add(Key(id), e->second.bus);
        }
        else if(t->second.phase == Phase::Ours) continue;
        t->second.phase = Phase::Ours;
        SetMode(id, e->second, t->second, e->second.direct, now);
    }
    for(auto t = taken.begin(); t != taken.end();)
    {
        if(wanted.count(t->first) || t->second.phase != Phase::Ours) { ++t; continue; }
        // One that is not there cannot be given back. Between two lists, wait for the new one.
        if(!entries.count(t->first) && !stale) { sender.Remove(Key(t->first)); t = taken.erase(t); continue; }
        t->second.phase = Phase::Settling;
        t->second.repeats = 0;
        sender.Drop(Key(t->first));
        ++t;
    }
}

void Devices::Show(const DeviceId& id, const Frame& frame)
{
    auto t = taken.find(id);
    if(t != taken.end() && t->second.phase == Phase::Ours && t->second.given_up_at < 0) sender.Want(Key(id), frame.colours, frame.urgent);
}

void Devices::Process(const Report& r, double now)
{
    if(r.reason != RGBCONTROLLER_UPDATE_REASON_UPDATELEDS && r.reason != RGBCONTROLLER_UPDATE_REASON_UPDATEMODE && r.reason != RGBCONTROLLER_UPDATE_REASON_SAVEMODE)
    {
        if(!stale) { stale = true; stale_since = now; } // its lights may have changed
        return;
    }
    auto e = entries.find(r.id);
    auto found = taken.find(r.id);
    if(e == entries.end() || found == taken.end()) return;
    Taken& t = found->second;
    Colours colours = Read(e->second);
    int mode = e->second.device->GetActiveMode();
    if(r.reason == RGBCONTROLLER_UPDATE_REASON_UPDATEMODE && !t.own_modes.empty() && t.own_modes.front() == mode)
    {
        t.own_modes.pop_front();
        if(!t.own_modes.empty()) return; // the user changed their mind; another one follows
    }
    bool known = std::find(t.recent.begin(), t.recent.end(), colours) != t.recent.end();

    if(t.phase == Phase::Ours)
    {
        bool foreign_mode = mode != e->second.direct;
        // Somebody chose other lighting: that is what to give back later.
        if(!known && (foreign_mode || r.reason == RGBCONTROLLER_UPDATE_REASON_UPDATELEDS)) t.colours = colours;
        if(foreign_mode)
        {
            t.mode = mode;
            t.own_modes.clear();
            if(t.given_up_at >= 0) { t.given_up_at = now; return; }
            if(++t.repeats > Sender::MostRepeats) { t.given_up_at = now; sender.Drop(Key(r.id)); return; }
            SetMode(r.id, e->second, t, e->second.direct, now);
            return;
        }
    }
    else if(t.phase == Phase::Checking && colours != t.colours && t.repeats < Sender::MostRepeats) { t.repeats++; t.phase = Phase::Restoring; }
    sender.Reported(Key(r.id), colours, now);
}

void Devices::Send(double now)
{
    std::lock_guard<std::mutex> lock(gate);
    for(const Sender::Send& s : sender.Due(now))
    {
        const DeviceId& id = by_key[s.id];
        auto e = entries.find(id);
        auto t = taken.find(id);
        if(e == entries.end() || t == taken.end()) continue;
        t->second.recent.push_back(s.colours);
        if(t->second.recent.size() > 8) t->second.recent.pop_front();
        Write(e->second, s.colours);
    }

    returning = false;
    for(auto t = taken.begin(); t != taken.end();)
    {
        const std::string key = Key(t->first);
        Taken& x = t->second;
        auto e = entries.find(t->first);
        if(x.phase == Phase::Ours)
        {
            if(x.given_up_at >= 0 && now - x.given_up_at > TryAgainMs && e != entries.end()) { x.given_up_at = -1; x.repeats = 0; SetMode(t->first, e->second, x, e->second.direct, now); }
            ++t;
            continue;
        }
        returning = true;
        if(e == entries.end())
        {
            if(stale) { ++t; continue; }
            t = taken.erase(t); // it was unplugged
            continue;
        }
        if(!sender.Quiet(key)) { ++t; continue; }
        // Each step waits for the report of the one before, because that overwrites OpenRGB's copy of the colors.
        if(x.phase == Phase::Settling)
        {
            x.phase = Phase::Restoring;
            SetMode(t->first, e->second, x, x.mode, now);
        }
        else if(x.phase == Phase::Restoring) { x.phase = Phase::Checking; Write(e->second, x.colours); sender.Hold(key, now); }
        else { sender.Remove(key); t = taken.erase(t); continue; }
        ++t;
    }
}

std::vector<DeviceId> Devices::Disturbed() const
{
    std::vector<DeviceId> result;
    for(auto& t : taken) if(t.second.phase == Phase::Ours && (t.second.given_up_at >= 0 || sender.Disturbed(Key(t.first)))) result.push_back(t.first);
    return result;
}
