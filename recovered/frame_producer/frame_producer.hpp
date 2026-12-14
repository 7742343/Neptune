#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <atomic>
#include <cstdint>

namespace neptune::producer {
struct Timing {
    std::int64_t last, milliseconds, interval, rate;
    std::uint64_t sample_index;
    std::array<std::uint64_t,8> intervals;
    std::atomic<std::uint64_t> sequence;
};
static_assert(sizeof(Timing)==112);
// Production stores the three shared clock words in frame_reads::Timing.
// These are the remaining producer-only globals; no duplicate clock copies.
struct TimingCounters {
    std::int64_t rate=0;
    std::uint64_t sample_index=0;
    std::array<std::uint64_t,8> intervals{};
    std::atomic<std::uint64_t> sequence{0};
};
struct TimingView {
    std::int64_t &last,&milliseconds,&interval,&rate;
    std::uint64_t& sample_index;
    std::array<std::uint64_t,8>& intervals;
    std::atomic<std::uint64_t>& sequence;
    TimingView(Timing& s) noexcept:last(s.last),milliseconds(s.milliseconds),interval(s.interval),
        rate(s.rate),sample_index(s.sample_index),intervals(s.intervals),sequence(s.sequence){}
    TimingView(std::int64_t& shared_last,std::int64_t& shared_ms,std::int64_t& shared_interval,
               TimingCounters& s) noexcept:last(shared_last),milliseconds(shared_ms),interval(shared_interval),
        rate(s.rate),sample_index(s.sample_index),intervals(s.intervals),sequence(s.sequence){}
};
struct Inputs {
    std::uint8_t producer_mode, active, business_mode; //2E86C8,2E8203,28EFF3 (NOT game_type28F3CA)
    std::int64_t frame_now;
};
struct System {
    void* user;
    std::int64_t (*clock)(void*); // Original B270C clock, 100-ns units.
    void (*produce_business)(void*); // Required real 54A28 implementation.
    decltype(&SetEvent) signal;
    decltype(&GetCurrentThread) current_thread;
    decltype(&SetThreadPriority) priority;
};
System windows_system(void*,std::int64_t(*)(void*),void(*)(void*)) noexcept;
// 47E8: eight-sample timing, mode-1 business call, atomic publication, then
// SetEvent. Does not fake/replace the still-incomplete 54A28 business body.
void step(Timing&,Inputs,HANDLE completion_event,const System&);
void step(TimingView,Inputs,HANDLE completion_event,const System&);
struct Worker {
    TimingView timing;
    std::atomic<std::uint32_t>& enabled;
    HANDLE completion_event;
    void* input_user;
    Inputs (*inputs)(void*);
    System system;
};
// 3CAC: priority=1, FTZ+DAZ, original enabled==1 loop and signed 3333-tick wait.
// The caller owns thread creation, stop/join and all state lifetimes.
DWORD WINAPI run(void*);
}
