#include "PadReader.h"
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <memory>
#include "HidPad.h"

static constexpr double PollMs = 4, ScanMs = 2000, SoonMs = 300, IdleMs = 100;

struct PadReader::Pad
{
    PadState state;
    PadUse use;
    int slot = -1;                  // XInput
    XReading reading;
    Inputs rests;
    bool any_reading = false;
    std::unique_ptr<HidPad> hid;    // or read directly
};

/// XInputGetCapabilitiesEx, which also tells the vendor and product. Windows has it, but does not document it.
struct CapabilitiesEx { XINPUT_CAPABILITIES caps; WORD vendor, product, version, unused; DWORD more; };
using GetCapabilitiesEx = DWORD(WINAPI*)(DWORD, DWORD, DWORD, CapabilitiesEx*);

/// The name a controller's driver gave it, or an empty text.
static std::string DriverName(const std::string& id)
{
    std::wstring key = L"System\\CurrentControlSet\\Control\\MediaProperties\\PrivateProperties\\Joystick\\OEM\\" + std::wstring(id.begin(), id.end());
    for(HKEY root : { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE })
    {
        wchar_t name[256] = {};
        DWORD size = sizeof name - sizeof(wchar_t);
        if(RegGetValueW(root, key.c_str(), L"OEMName", RRF_RT_REG_SZ, nullptr, name, &size) != ERROR_SUCCESS) continue;
        char text[768] = {};
        WideCharToMultiByte(CP_UTF8, 0, name, -1, text, sizeof text - 1, nullptr, nullptr);
        std::string t = text;
        t.erase(0, t.find_first_not_of(" \t"));
        t.erase(t.find_last_not_of(" \t") + 1);
        if(!t.empty()) return t;
    }
    return "";
}

PadReader::PadReader() {}
PadReader::~PadReader() { stopping = true; pause.Wake(); if(thread.joinable()) thread.join(); }
void PadReader::OnChange(std::function<void()> f) { changed = std::move(f); thread = std::thread(&PadReader::Loop, this); }
std::vector<PadState> PadReader::All() { std::lock_guard<std::mutex> lock(gate); return all; }
PadState PadReader::Used() { std::lock_guard<std::mutex> lock(gate); return used; }
Inputs PadReader::Take() { std::lock_guard<std::mutex> lock(gate); return presses.Take(); }
PadSource::Pressed PadReader::LastPress() { std::lock_guard<std::mutex> lock(gate); return last; }

bool PadReader::Scan(std::vector<std::unique_ptr<Pad>>& pads, std::set<int>& unlisted)
{
    static const GetCapabilitiesEx capabilities_ex = (GetCapabilitiesEx)GetProcAddress(GetModuleHandleW(L"xinput1_4.dll"), (LPCSTR)108);
    bool soon = false;
    std::vector<HidPad::Found> found = HidPad::Find();
    for(int i = 0; i < XUSER_MAX_COUNT; i++)
    {
        XINPUT_STATE s;
        if(std::any_of(pads.begin(), pads.end(), [i](auto& p) { return p->slot == i; }) || XInputGetState(i, &s) != ERROR_SUCCESS) continue;
        CapabilitiesEx c = {};
        if(!capabilities_ex || capabilities_ex(1, i, 0, &c) != ERROR_SUCCESS) { c = {}; XInputGetCapabilities(i, 0, &c.caps); }
        std::vector<std::string> listed, taken;
        for(auto& f : found) if(f.xbox_style) listed.push_back(f.id);
        for(auto& p : pads) if(p->slot >= 0) taken.push_back(p->state.id);
        std::string id = IdFor(c.vendor, c.product, c.caps.SubType, listed, taken, unlisted.count(i) > 0);
        if(id.empty()) { unlisted.insert(i); soon = true; continue; }
        unlisted.erase(i);
        BYTE t = c.caps.SubType;
        auto p = std::make_unique<Pad>();
        p->slot = i;
        p->state.id = id;
        p->state.kind = t == XINPUT_DEVSUBTYPE_GUITAR || t == XINPUT_DEVSUBTYPE_GUITAR_ALTERNATE || t == XINPUT_DEVSUBTYPE_GUITAR_BASS ? PadKind::Guitar : t == XINPUT_DEVSUBTYPE_DRUM_KIT ? PadKind::Drums : PadKind::Gamepad;
        p->state.name = p->state.kind == PadKind::Guitar ? "Guitar" : p->state.kind == PadKind::Drums ? "Drum kit" : "Xbox controller";
        pads.push_back(std::move(p));
    }
    for(auto& f : found)
    {
        if(f.xbox_style || std::any_of(pads.begin(), pads.end(), [&](auto& p) { return p->hid && p->hid->Path() == f.path; })) continue;
        auto hid = HidPad::Open(f.path);
        if(!hid) continue;
        auto p = std::make_unique<Pad>();
        p->hid = std::move(hid);
        p->state.id = f.id;
        p->state.name = DriverName(f.id);
        if(p->state.name.empty()) p->state.name = "Game controller";
        pads.push_back(std::move(p));
    }
    return soon;
}

void PadReader::Loop()
{
    std::vector<std::unique_ptr<Pad>> pads;
    std::set<int> unlisted;
    PadUse* current = nullptr;
    double next_scan = 0;
    while(!stopping)
    {
        double now = Pause::Now();
        bool news = false;
        // Asking for controllers that are not there is slow, so that is done only now and then.
        if(now >= next_scan) { size_t before = pads.size(); next_scan = now + (Scan(pads, unlisted) ? SoonMs : ScanMs); news = pads.size() != before; }

        for(size_t i = 0; i < pads.size();)
        {
            Pad& p = *pads[i];
            Inputs inputs;
            bool here, fresh = false;
            if(p.hid) here = p.hid->Read(inputs, fresh);
            else
            {
                XINPUT_STATE s = {};
                here = XInputGetState(p.slot, &s) == ERROR_SUCCESS;
                XReading r{ s.Gamepad.wButtons, s.Gamepad.bLeftTrigger, s.Gamepad.bRightTrigger, s.Gamepad.sThumbLX, s.Gamepad.sThumbLY, s.Gamepad.sThumbRX, s.Gamepad.sThumbRY };
                fresh = here && (!p.any_reading || !(r == p.reading));
                if(fresh) { p.reading = r; inputs = FromXInput(p.state.kind, r, p.rests); }
            }
            if(!here)
            {
                if(current == &p.use) current = nullptr;
                pads.erase(pads.begin() + i);
                news = true;
                continue;
            }
            if(fresh) { p.any_reading = true; news |= inputs != p.state.inputs; p.state.inputs = inputs; p.use.Update(inputs, now); }
            else p.use.Unchanged();
            i++;
        }

        std::vector<PadUse*> uses;
        for(auto& p : pads) uses.push_back(&p->use);
        PadUse* before = current;
        current = PadUse::Choose(uses, current, now);
        if(news || current != before)
        {
            {
                std::lock_guard<std::mutex> lock(gate);
                all.clear();
                PadState next;
                for(auto& p : pads)
                {
                    all.push_back(p->state);
                    if(&p->use == current) next = p->state;
                    if(!p->use.Rose().empty()) last = { last.count + 1, p->state.id, p->use.Rose() };
                }
                if(next.id != used.id) presses.Clear();
                if(!next.id.empty()) presses.Add(next.inputs);
                used = next;
            }
            changed();
        }
        pause.Wait(pads.empty() ? IdleMs : PollMs);
    }
}
