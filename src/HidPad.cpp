#include "HidPad.h"
#include <windows.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <algorithm>
#include <cwctype>

static const USAGE Desktop = 1, Joystick = 4, Gamepad = 5, Hat = 0x39, ButtonPage = 9;

static Inputs Resting()
{
    Inputs d;
    for(const std::string& i : InputsOf(PadKind::Other)) d[i] = 0;
    return d;
}

std::vector<HidPad::Found> HidPad::Find()
{
    std::vector<Found> result;
    UINT count = 0;
    GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST));
    std::vector<RAWINPUTDEVICELIST> list(count + 8); // one may be added in between
    count = (UINT)list.size();
    UINT got = GetRawInputDeviceList(list.data(), &count, sizeof(RAWINPUTDEVICELIST));
    if(got == (UINT)-1) return result;
    for(UINT i = 0; i < got; i++)
    {
        if(list[i].dwType != RIM_TYPEHID) continue;
        RID_DEVICE_INFO info = {};
        info.cbSize = sizeof info;
        UINT size = sizeof info;
        if((int)GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICEINFO, &info, &size) <= 0) continue;
        if(info.hid.usUsagePage != Desktop || (info.hid.usUsage != Joystick && info.hid.usUsage != Gamepad)) continue;
        wchar_t path[512] = {};
        size = 511;
        if((int)GetRawInputDeviceInfoW(list[i].hDevice, RIDI_DEVICENAME, path, &size) <= 0) continue;
        std::wstring upper = path;
        for(wchar_t& c : upper) c = (wchar_t)std::towupper(c);
        char id[32];
        std::snprintf(id, sizeof id, "VID_%04X&PID_%04X", (unsigned)info.hid.dwVendorId & 0xFFFF, (unsigned)info.hid.dwProductId & 0xFFFF);
        result.push_back({ path, id, upper.find(L"IG_") != std::wstring::npos });
    }
    return result;
}

std::unique_ptr<HidPad> HidPad::Open(const std::wstring& path)
{
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if(file == INVALID_HANDLE_VALUE) return nullptr;
    PHIDP_PREPARSED_DATA layout = nullptr;
    if(!HidD_GetPreparsedData(file, &layout)) { CloseHandle(file); return nullptr; }

    std::unique_ptr<HidPad> p(new HidPad);
    p->path = path; p->file = file; p->layout = layout;
    p->stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HIDP_CAPS caps = {};
    if(HidP_GetCaps(layout, &caps) == HIDP_STATUS_SUCCESS) p->report_size = caps.InputReportByteLength;
    p->most_buttons = HidP_MaxUsageListLength(HidP_Input, ButtonPage, layout);
    HIDP_VALUE_CAPS hats[4] = {};
    USHORT count = 4;
    if(HidP_GetSpecificValueCaps(HidP_Input, Desktop, 0, Hat, hats, &count, layout) == HIDP_STATUS_SUCCESS && count > 0) { p->hat_min = hats[0].LogicalMin; p->hat_max = hats[0].LogicalMax; }
    p->memory.Add(Resting());
    p->thread = std::thread(&HidPad::Loop, p.get());
    return p;
}

HidPad::~HidPad()
{
    if(stop) SetEvent(stop);
    if(thread.joinable()) thread.join();
    if(layout) HidD_FreePreparsedData((PHIDP_PREPARSED_DATA)layout);
    if(file) CloseHandle(file);
    if(stop) CloseHandle(stop);
}

bool HidPad::Read(Inputs& inputs, bool& changed)
{
    std::lock_guard<std::mutex> lock(gate);
    changed = fresh;
    fresh = false;
    if(changed) { inputs = memory.Take(); fresh = inputs != memory.Take(); } // a tap that is already over needs another look
    return !gone;
}

void HidPad::Loop()
{
    PHIDP_PREPARSED_DATA data = (PHIDP_PREPARSED_DATA)layout;
    std::vector<char> report(std::max(1u, report_size));
    std::vector<USAGE> pressed(std::max(1u, most_buttons));
    OVERLAPPED o = {};
    o.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    while(true)
    {
        ResetEvent(o.hEvent);
        DWORD length = 0;
        if(!ReadFile(file, report.data(), (DWORD)report.size(), nullptr, &o) && GetLastError() != ERROR_IO_PENDING) break;
        HANDLE both[] = { stop, o.hEvent };
        if(WaitForMultipleObjects(2, both, FALSE, INFINITE) != WAIT_OBJECT_0 + 1)
        {
            CancelIoEx(file, &o);
            GetOverlappedResult(file, &o, &length, TRUE); // the buffer is Windows' until this returns
            break;
        }
        if(!GetOverlappedResult(file, &o, &length, FALSE) || length == 0) break;
        // Controllers may send other kinds of reports in between; those say nothing about buttons.
        ULONG count = (ULONG)pressed.size(), hat = 0;
        if(HidP_GetUsages(HidP_Input, ButtonPage, 0, pressed.data(), &count, data, report.data(), length) != HIDP_STATUS_SUCCESS) continue;
        Inputs d = Resting();
        for(ULONG i = 0; i < count; i++) d[std::to_string(pressed[i])] = 1;
        if(HidP_GetUsageValue(HidP_Input, Desktop, 0, Hat, &hat, data, report.data(), length) == HIDP_STATUS_SUCCESS) SetHat(d, (long)hat, hat_min, hat_max);
        std::lock_guard<std::mutex> lock(gate);
        memory.Add(d);
        fresh = true;
    }
    CloseHandle(o.hEvent);
    std::lock_guard<std::mutex> lock(gate);
    gone = true;
}
