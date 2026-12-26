#include "Pause.h"
#include <chrono>
#include <windows.h>

Pause::Pause()
{
    timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, Windows 10 1803 */, TIMER_ALL_ACCESS);
    if(!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    woken = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

Pause::~Pause() { CloseHandle(timer); CloseHandle(woken); }

void Pause::Wait(double ms)
{
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)(ms * 10000);
    HANDLE both[] = { woken, timer };
    if(SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForMultipleObjects(2, both, FALSE, (DWORD)ms + 100);
    else WaitForSingleObject(woken, (DWORD)ms + 1);
}

void Pause::Wake() { SetEvent(woken); }

double Pause::Now() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
