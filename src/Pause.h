#pragma once
#include <functional>

/// Waits precisely, because Windows rounds ordinary sleeps up to about 15 ms, and can be woken early from any thread.
class Pause
{
public:
    Pause();
    ~Pause();
    Pause(const Pause&) = delete;
    void Wait(double ms);
    void Wake();
    /// Milliseconds since some moment in the past.
    static double Now();

private:
    void* timer;
    void* woken;
};
