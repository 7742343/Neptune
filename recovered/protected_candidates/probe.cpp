#include "event_signal_candidate.hpp"
#include <iostream>
#include <string>
static int api_result;
static std::uintptr_t expected_handle;
static volatile std::uint64_t* a;
static volatile std::uint32_t* b;
static volatile std::uint8_t* c;
static bool callback_ok;
static int callback(std::uintptr_t h) {
    callback_ok = h == expected_handle && *a == 1 && *b == 0 && *c == 0;
    return api_result;
}
int main() {
    std::uint64_t v64;
    std::uint32_t v32;
    unsigned flag;
    std::uintptr_t handle;
    while (std::cin >> v64 >> v32 >> flag >> handle >> api_result) {
        volatile std::uint64_t s64=v64;
        volatile std::uint32_t s32=v32;
        volatile std::uint8_t s8=static_cast<std::uint8_t>(flag);
        a=&s64;b=&s32;c=&s8;expected_handle=handle;callback_ok=false;
        const auto result=neptune::recovered::request_stop_signal_sequential_candidate(
            {s64,s32,s8,handle},callback);
        std::cout << s64 << ' ' << s32 << ' ' << unsigned(s8) << ' ' << result
                  << ' ' << callback_ok << '\n';
    }
}

