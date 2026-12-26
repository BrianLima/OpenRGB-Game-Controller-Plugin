#pragma once
#include <map>
#include <string>
#include <vector>
#include "Colour.h"

/// Decides when each device gets its next picture. All times are in milliseconds.
///
/// OpenRGB's service queues updates, so sending faster than a device can write makes the lights lag more and more.
/// It reports an update as accepted once the update before it has been written; the end of a write is not reported.
class Sender
{
public:
    struct Send { std::string id; Colours colours; };

    /// Devices with the same bus share one connection and take turns. A new device is timed first, with a few updates in a row.
    void Add(const std::string& id, const std::string& bus);
    void Remove(const std::string& id);
    void Clear() { devices.clear(); buses.clear(); }
    /// Something else was just sent to the device, such as a change of mode. Its report has to come first.
    void Hold(const std::string& id, double now);
    /// The picture the device should show. Replaces one that has not been sent yet.
    void Want(const std::string& id, const Colours& colours, bool urgent);
    /// Forgets the picture, so nothing more is sent until there is a new one.
    void Drop(const std::string& id);
    /// What to send now, the most urgent first.
    std::vector<Send> Due(double now);
    /// OpenRGB reported an accepted update and the colours it now has for the device.
    void Reported(const std::string& id, const Colours& colours, double now);
    /// Something else keeps changing the colours of this device, so they are not repaired until it has been quiet.
    bool Disturbed(const std::string& id) const;
    /// Something is under way or waiting for its turn.
    bool Waiting() const;
    /// Nothing is under way for this device.
    bool Quiet(const std::string& id) const;

    static constexpr double SilentMs = 250, ShortestMs = 16, LongestMs = 200, CalmMs = 5000;
    static constexpr int MostRepeats = 3, Timings = 2;

private:
    struct Bus { double free_at = -1e9; int devices = 0; };
    struct Device
    {
        std::string bus;
        Colours wanted, sent;
        bool any_wanted = false, any_sent = false, urgent = false, under_way = false;
        bool holding = false;               // what is under way is not a picture
        double sent_at = 0, started_at = -1e9, writes_ms = 25, last_turn = -1e9;
        int repeats = 0;                    // pictures sent again because something else had changed the colours
        double last_foreign = -1e9;
        bool any_timed = false;             // the first report only starts the clock
        int timings = 0;                    // how many writes in a row have been timed, up to Timings
    };
    std::map<std::string, Device> devices;
    std::map<std::string, Bus> buses;
};
