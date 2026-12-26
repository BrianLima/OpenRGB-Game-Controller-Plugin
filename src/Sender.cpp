#include "Sender.h"
#include <algorithm>

void Sender::Add(const std::string& id, const std::string& bus)
{
    Device d;
    d.bus = bus;
    Remove(id);
    devices[id] = d;
    buses[bus].devices++;
}

void Sender::Remove(const std::string& id)
{
    auto d = devices.find(id);
    if(d == devices.end()) return;
    buses[d->second.bus].devices--;
    devices.erase(d);
}

void Sender::Hold(const std::string& id, double now)
{
    auto d = devices.find(id);
    if(d == devices.end()) return;
    d->second.under_way = d->second.holding = true;
    d->second.any_sent = false; // whatever it shows now, it needs a new picture
    d->second.sent_at = now;
}

void Sender::Want(const std::string& id, const Colours& colours, bool urgent)
{
    auto d = devices.find(id);
    if(d == devices.end()) return;
    d->second.wanted = colours;
    d->second.any_wanted = true;
    d->second.urgent |= urgent;
}

void Sender::Drop(const std::string& id)
{
    auto d = devices.find(id);
    if(d != devices.end()) d->second.any_wanted = d->second.urgent = false;
}

bool Sender::Waiting() const
{
    for(auto& entry : devices)
    {
        const Device& d = entry.second;
        if(d.under_way || (d.any_wanted && (!d.any_sent || d.wanted != d.sent || d.timings < Timings))) return true;
    }
    return false;
}

std::vector<Sender::Send> Sender::Due(double now)
{
    std::vector<std::pair<std::string, Device*>> ready;
    for(auto& entry : devices)
    {
        Device& d = entry.second;
        if(d.under_way && now - d.sent_at >= SilentMs)
        {
            d.under_way = false;
            if(!d.holding) d.timings = Timings; // it does not report, so it cannot be timed
            d.holding = false;
        }
        if(d.repeats > 0 && now - d.last_foreign > CalmMs)
        {
            if(d.repeats >= MostRepeats) d.any_sent = false; // it may still show the other colours
            d.repeats = 0;
        }
        if(d.under_way || !d.any_wanted) continue;
        bool timing = d.any_sent && d.timings < Timings;
        if(d.any_sent && d.wanted == d.sent && !timing) { d.urgent = false; continue; }
        ready.push_back({ entry.first, &d });
    }
    // New presses first, then whoever has waited longest.
    std::stable_sort(ready.begin(), ready.end(), [](auto& a, auto& b) { return a.second->urgent != b.second->urgent ? a.second->urgent : a.second->last_turn < b.second->last_turn; });

    // While a device is being timed, others on the same connection would spoil the result.
    std::map<std::string, std::string> timed;
    for(auto& entry : devices) if(entry.second.any_wanted && entry.second.timings < Timings && !timed.count(entry.second.bus)) timed[entry.second.bus] = entry.first;

    std::vector<Send> result;
    for(auto& entry : ready)
    {
        Device& d = *entry.second;
        Bus& bus = buses[d.bus];
        // A press does not wait for the estimate: the service passes it on the moment the device is ready.
        auto t = timed.find(d.bus);
        if(!d.urgent && t != timed.end() && t->second != entry.first) continue;
        if(!d.urgent && now < bus.free_at && !(d.any_sent && d.timings < Timings)) continue;
        result.push_back({ entry.first, d.wanted });
        d.sent = d.wanted;
        d.any_sent = true;
        d.urgent = false;
        d.under_way = true;
        d.sent_at = d.last_turn = now;
        bus.free_at = std::max(bus.free_at, now) + d.writes_ms;
    }
    return result;
}

void Sender::Reported(const std::string& id, const Colours& colours, double now)
{
    auto found = devices.find(id);
    if(found == devices.end()) return;
    Device& d = found->second;
    if(d.under_way)
    {
        // Reports come when the previous write has ended. Right after another update that shows how long writes take.
        bool shared = buses[d.bus].devices > 1, late = now - d.sent_at > 4;
        double took = std::clamp((now - d.started_at) * (shared ? 1.1 : 1.0) + 1, ShortestMs, LongestMs);
        if(d.holding) {}
        else if(d.timings < Timings) { if(d.any_timed) { d.writes_ms = d.timings++ ? std::min(d.writes_ms, took) : took; } d.any_timed = true; }
        // On a shared connection a late report may be another device's fault, and one in time proves nothing.
        else if(shared) { if(late) d.writes_ms = std::min(LongestMs, d.writes_ms * 1.05); }
        else if(late && d.sent_at - d.started_at < LongestMs) d.writes_ms = took;
        else if(!late) d.writes_ms = std::max(ShortestMs, d.writes_ms * 0.95);
        d.started_at = now;
        d.under_way = d.holding = false;
        buses[d.bus].free_at = std::max(buses[d.bus].free_at, now + d.writes_ms);
    }
    if(!d.any_sent) return;
    if(colours == d.sent) return;
    d.last_foreign = now;
    if(d.repeats < MostRepeats) { d.repeats++; d.any_sent = false; } // someone else changed them: send again
}

bool Sender::Disturbed(const std::string& id) const
{
    auto d = devices.find(id);
    return d != devices.end() && d->second.repeats >= MostRepeats;
}

bool Sender::Quiet(const std::string& id) const
{
    auto d = devices.find(id);
    return d == devices.end() || !d->second.under_way;
}
