#include "Picture.h"
#include <algorithm>
#include <cmath>
#include <set>

Rgb Picture::Share(Rgb below, std::vector<const ButtonLight*> on, int groups, int group) const
{
    if(on.empty()) return below;
    // With fewer groups than colors only the newest get one. They are in the order of the setup, so that the same buttons always look the same.
    std::vector<const ButtonLight*> shown(on.end() - std::min(on.size(), (size_t)groups), on.end());
    std::sort(shown.begin(), shown.end());
    const ButtonLight* b = shown[group % shown.size()];
    double level = buttons.at(b->input).level;
    if(level >= 1) return b->colour;
    on.erase(std::find(on.begin(), on.end(), b));
    return Mix(Share(below, std::move(on), groups, group), b->colour, level);
}

std::map<DeviceId, Frame> Picture::Step(const ControllerSetup& setup, const std::vector<DeviceLayout>& devices, const Inputs& inputs, double elapsed, bool resting)
{
    std::map<std::string, bool> fresh;
    bool new_colour = false;
    moving = false;
    for(const ButtonLight& b : setup.buttons)
    {
        Button& s = buttons[b.input];
        auto i = inputs.find(b.input);
        double now = i == inputs.end() ? 0 : i->second;
        fresh[b.input] = now - s.held >= Press;
        if(fresh[b.input] || (now > 0 && s.held <= 0)) { s.turn = ++turns; new_colour |= b.action == Action::Colour; }
        s.held = now;
        if(b.action == Action::Colour)
        {
            s.level = std::max(now, s.level - elapsed / FadeSeconds);
            moving |= s.level > now;
        }
        else
        {
            // A tap shorter than the transition still goes all the way before it returns.
            s.goal = s.level >= s.goal ? now : std::max(s.goal, now);
            double step = b.transition_ms <= 0 ? 1 : elapsed * 1000 / b.transition_ms;
            s.level += std::clamp(s.goal - s.level, -step, step);
            moving |= s.level != now;
        }
    }
    for(const ButtonLight& b : setup.buttons) { Button& s = buttons[b.input]; s.past = s.held <= 0 && (s.past || new_colour); }
    const double to = resting ? 1 : 0, most = elapsed / RestSeconds;
    rest += std::clamp(to - rest, -most, most);
    moving |= rest != to;
    auto rested = [this](double brightness) { return brightness + (1 - brightness) * rest; };
    const Background& behind = setup.background;
    phase = std::fmod(phase + elapsed * 0.006 * behind.speed, 1.0);

    // The button pressed last is painted last.
    std::vector<const ButtonLight*> order;
    for(const ButtonLight& b : setup.buttons) if(b.action == Action::Colour) order.push_back(&b);
    std::stable_sort(order.begin(), order.end(), [this](auto* a, auto* b) { return buttons[a->input].turn < buttons[b->input].turn; });

    std::map<DeviceId, Frame> result;
    for(const DeviceLayout& d : devices)
    {
        bool taken = false;
        for(const ButtonLight& b : setup.buttons) { auto l = b.lights.find(d.id); taken |= l != b.lights.end() && !l->second.empty(); }
        if(!taken) continue;

        Frame& f = result[d.id];
        f.colours.resize(d.x.size());
        for(size_t i = 0; behind.kind != Behind::Off && i < d.x.size(); i++) f.colours[i] = Mix({}, behind.kind == Behind::Solid ? behind.colour : Hue(0.6 * d.x[i] - phase + 1), rested(behind.brightness / 100.0));

        auto each = [&](const ButtonLight& b, auto what)
        {
            auto l = b.lights.find(d.id);
            if(l == b.lights.end()) return;
            for(int n : l->second) if(n >= 0 && n < (int)f.colours.size()) { what(n); f.urgent |= fresh[b.input]; }
        };
        std::vector<std::vector<const ButtonLight*>> on(f.colours.size());
        for(const ButtonLight* b : order)
        {
            const Button& s = buttons[b->input];
            each(*b, [&](int n) { if(s.past) f.colours[n] = Mix(f.colours[n], b->colour, s.level); else if(s.level > 0) on[n].push_back(b); });
        }
        // The lights with several colors are counted along each strip, and divided into groups that take turns.
        auto part = [&d](size_t n) { return n < d.part.size() ? d.part[n] : 0; };
        std::map<int, std::set<double>> shared;
        for(size_t n = 0; n < on.size(); n++) if(on[n].size() > 1) shared[part(n)].insert(d.x[n]);
        for(size_t n = 0; n < on.size(); n++)
        {
            int groups = 1, group = 0;
            if(on[n].size() > 1)
            {
                const std::set<double>& places = shared[part(n)];
                groups = std::clamp(setup.groups, 1, (int)places.size());
                group = (int)std::distance(places.begin(), places.find(d.x[n])) * groups / (int)places.size();
            }
            f.colours[n] = Share(f.colours[n], std::move(on[n]), groups, group);
        }

        // Of several brightness buttons on a light the one pressed furthest decides, so resting ones do not darken it.
        std::map<int, const ButtonLight*> dimmers;
        for(const ButtonLight& b : setup.buttons) if(b.action == Action::Brightness) each(b, [&](int n) { auto& m = dimmers[n]; if(!m || buttons[b.input].level > buttons[m->input].level) m = &b; });
        for(auto& m : dimmers) f.colours[m.first] = Mix({}, f.colours[m.first], rested((m.second->released + (m.second->pressed - m.second->released) * buttons[m.second->input].level) / 100.0));
    }
    moving = !result.empty() && (moving || (behind.kind == Behind::Rainbow && behind.speed > 0));
    return result;
}
