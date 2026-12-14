#pragma once
#include "../font_raster/font_raster.hpp"
#include <array>
#include <atomic>
#include <string>

namespace neptune::business_owner {
// Original 1C660: ten formatted records at 28F160, next index at 28F200.
// The original server uploader is deliberately not attached. Retaining this
// local ring is not a login result, nor is it the B3F44 file diagnostic FIFO.
class LocalEvents {
    struct Entry {char* text=nullptr;std::uint64_t size=0;};
    font::RasterMemory memory_;
    std::array<Entry,10> entries_{};
    std::uint32_t next_=0;
    std::atomic_flag lock_=ATOMIC_FLAG_INIT;
    void lock()noexcept;
    void unlock()noexcept;
public:
    explicit LocalEvents(font::RasterMemory memory):memory_(memory){}
    ~LocalEvents(); // after producers have stopped
    LocalEvents(const LocalEvents&)=delete;
    LocalEvents& operator=(const LocalEvents&)=delete;
    void emit(const char*,const std::uint64_t*);
    // Copy physical slots while holding the original ring lock. No consumer
    // removes records or sends them to any server.
    std::array<std::string,10> snapshot();
};
}
