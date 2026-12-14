#pragma once
#include "../peripheral_reads/peripheral_reads.hpp"
#include <cstdint>
namespace neptune::peripheral_results {
struct State {
    std::uint32_t previous_query,stable_query; // 2859C4 / 28F070
    std::uint32_t progress_count,progress_snapshot,progress_reference; // 2A4914/18,28F078
    std::uint8_t progress_pending,retries; // 2A491C / 5EB808
    std::int64_t last_communication; // 5EB810, original clock units
    std::int32_t language; // 28EFF4, valid application domain 0..12
    // The selected target and E9840 share original 28F070. The scalar above
    // remains input/output storage only for standalone component callers.
    std::uint32_t* canonical_stable_query=nullptr;
    // Original 28F078 is incremented by the accepted 12E90 authorization
    // response. Keep the original comparator for standalone differential
    // consumers; the local application has no remote authorization producer.
    bool require_remote_progress=true;
    std::uint32_t stable_query_value() const noexcept {
        return canonical_stable_query?*canonical_stable_query:stable_query;
    }
    void publish_stable_query(std::uint32_t value) noexcept {
        if(canonical_stable_query)*canonical_stable_query=value;else stable_query=value;
    }
};
enum class Message : unsigned {Restored,Error,Countdown};
const char16_t* message(Message,std::int32_t language);
struct Api {
    void* user;
    void(*notice)(void*,const char16_t*,std::uint32_t argument);
    // Original CAA4 boundary. Must not return; the independent shutdown module
    // owns its thread/watchdog/runtime cleanup, not this peripheral consumer.
    void(*terminate)(void*);
    memory::Refresh refresh;
};
// E9840: consumes the actual E963C buffers. Does not issue fabricated reads or
// turn communication errors into success. 10334 consumes the live query_status.
void consume(peripheral_reads::State&,State&,std::int64_t now,const Api&);
void consume(peripheral_reads::State&,State&,peripheral_reads::Buffers,std::int64_t now,const Api&);
}
