#pragma once

// Recovered complete native routine RVA [0x1E18C, 0x1E2E4).
// Names describe observed consumers; they are not original debug symbols.
#ifndef _WIN64
#error This recovered layout and adapter require Windows x64.
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace neptune::position_sharing {

inline constexpr std::uintptr_t original_state_rva = 0x296840;
inline constexpr std::size_t state_size = 0x9148;

// Four contiguous 32-bit control words. Individual roles not proven by
// initialization alone retain neutral names; word_1 has the -1 sentinel.
struct BufferControl {
    std::uint32_t word_0;
    std::int32_t word_1;
    std::uint32_t word_2;
    std::uint32_t word_3;
};

struct SharingConfiguration {
    std::uint8_t share_enabled;                  // 0x29F860
    std::uint8_t share_self;
    std::uint8_t share_teammates;
    std::uint8_t effective_share_enabled;
    std::uint8_t effective_share_self;
    std::uint8_t effective_share_teammates;
    std::uint8_t configuration_frozen_inferred;
    std::uint8_t bigmap_team_icon;
    std::uint16_t bigmap_icon_size;
    std::uint8_t minimap_team_icon;
    std::uint8_t reserved_0B;
    std::uint16_t minimap_icon_size;
    std::uint16_t dot_size;
    std::uint16_t dot_color;
    std::uint16_t draw_distance;
    std::uint8_t draw_name;
    std::uint8_t reserved_15;
    std::uint16_t draw_name_maxlen;
    std::uint16_t draw_font_size;
    std::uint16_t draw_info_color;
    std::uint32_t permission_mask;
};

// Inputs consumed by the complete native status publisher 1EC14. The counters
// are LONG because the original reads them with LOCK CMPXCHG dword,0,0.
struct UiSource {
    LONG connection_status;                    // 29F910: 0..3, other -> label 0
    std::array<char16_t,33> peer_description;    // 29F914, terminated UTF-16
    std::uint8_t description_enabled;           // 29F956
    std::uint8_t protocol_mismatch;             // 29F957
    LONG round_trip_ms;                         // 29F958
    LONG transmitted_packets_per_second;        // 29F95C
    LONG received_packets_per_second;           // 29F960
    LONG transmitted_bytes_per_second;          // 29F964
    LONG received_bytes_per_second;             // 29F968
    std::array<std::uint8_t,0x1C> reserved_005C;
};
static_assert(sizeof(UiSource)==0x78 && alignof(UiSource)==4);
static_assert(offsetof(UiSource,description_enabled)==0x46);
static_assert(offsetof(UiSource,protocol_mismatch)==0x47);
static_assert(offsetof(UiSource,round_trip_ms)==0x48);
static_assert(offsetof(UiSource,received_bytes_per_second)==0x58);

// Exact initialization extent. The WSA-started byte at RVA 0x29F988 is NOT
// part of this object. Do not extend the first memset across that boundary.
struct alignas(8) State {
    std::array<std::uint8_t, 0x18> reserved_0000;
    std::uint64_t socket;                        // +0x0018
    std::array<std::uint8_t, 0x44> reserved_0020;
    std::uint32_t selected_identifier;          // +0x0064, 2968A4
    LONG active_identifier;                    // +0x0068, 2968A8, atomic
    std::array<std::uint8_t, 0x4C> reserved_006C;
    std::uint64_t selected_since;               // +0x00B8, 2968F8
    std::array<std::uint8_t, 8> reserved_00C0;
    std::uint8_t selection_committed;            // +0x00C8, 296908
    std::uint8_t connection_state;               // +0x00C9
    std::array<std::uint8_t, 6> reserved_00CA;
    HANDLE thread_handle;                       // +0x00D0
    std::array<std::uint8_t, 0x2C> reserved_00D8;
    std::uint32_t ui_buffer_selector;            // +0x0104
    std::uint32_t ui_reader_gate;                // +0x0108
    std::array<std::uint8_t, 4> reserved_010C;
    CRITICAL_SECTION critical_section;          // +0x0110, 40 bytes
    HANDLE wake_event;                          // +0x0138
    std::array<std::uint8_t, 0xCF4> reserved_0140;
    BufferControl control_297674;                // +0x0E34
    std::array<std::uint8_t, 0x2188> reserved_0E44;
    BufferControl control_29980C;                // +0x2FCC
    std::array<std::uint8_t, 0xE0> reserved_2FDC;
    BufferControl control_2998FC;                // +0x30BC
    std::array<std::uint8_t, 0x48A4> reserved_30CC;
    std::array<std::uintptr_t, 256> lookup_buckets; // +0x7970, 0x800 bytes
    std::array<std::uint8_t, 0xDC0> reserved_8170;
    std::uint64_t value_29F770;                  // +0x8F30
    std::array<std::uint8_t, 0xE4> reserved_8F38;
    LONG update_period_inferred;                // +0x901C, original XCHG
    SharingConfiguration config;                // +0x9020
    SRWLOCK lock;                               // +0x9040
    std::array<std::uint8_t, 0x88> reserved_9048;
    UiSource ui_source;                         // +0x90D0, consumed by 1EC14
};

static_assert(sizeof(void*) == 8 && sizeof(LONG) == 4);
static_assert(sizeof(CRITICAL_SECTION) == 40 && sizeof(SRWLOCK) == 8);
static_assert(sizeof(BufferControl) == 16);
static_assert(sizeof(SharingConfiguration) == 0x20);
static_assert(offsetof(SharingConfiguration, draw_distance) == 0x12);
static_assert(offsetof(SharingConfiguration, permission_mask) == 0x1C);
static_assert(std::is_standard_layout_v<State> && std::is_trivially_copyable_v<State>);
static_assert(alignof(State) == 8 && sizeof(State) == state_size);
#define NEPTUNE_STATE_OFFSET(member, expected) static_assert(offsetof(State, member) == expected)
NEPTUNE_STATE_OFFSET(socket, 0x0018);
NEPTUNE_STATE_OFFSET(selected_identifier, 0x0064);
NEPTUNE_STATE_OFFSET(active_identifier, 0x0068);
NEPTUNE_STATE_OFFSET(selected_since, 0x00B8);
NEPTUNE_STATE_OFFSET(selection_committed, 0x00C8);
NEPTUNE_STATE_OFFSET(connection_state, 0x00C9);
NEPTUNE_STATE_OFFSET(thread_handle, 0x00D0);
NEPTUNE_STATE_OFFSET(ui_buffer_selector, 0x0104);
NEPTUNE_STATE_OFFSET(ui_reader_gate, 0x0108);
NEPTUNE_STATE_OFFSET(critical_section, 0x0110);
NEPTUNE_STATE_OFFSET(wake_event, 0x0138);
NEPTUNE_STATE_OFFSET(control_297674, 0x0E34);
NEPTUNE_STATE_OFFSET(control_29980C, 0x2FCC);
NEPTUNE_STATE_OFFSET(control_2998FC, 0x30BC);
NEPTUNE_STATE_OFFSET(lookup_buckets, 0x7970);
NEPTUNE_STATE_OFFSET(value_29F770, 0x8F30);
NEPTUNE_STATE_OFFSET(update_period_inferred, 0x901C);
NEPTUNE_STATE_OFFSET(config, 0x9020);
NEPTUNE_STATE_OFFSET(lock, 0x9040);
NEPTUNE_STATE_OFFSET(ui_source, 0x90D0);
#undef NEPTUNE_STATE_OFFSET

// Four actual external dependencies of this routine. The memset boundary is
// explicit so tests can observe its exact range and repeated clearing order.
// The native atomic XCHG is NOT supplied by a test stub: initialize() uses
// InterlockedExchange on the real aligned LONG member in every build.
struct InitializationApi {
    void* context;
    void* (*fill_memory)(void*, void*, int, std::size_t);
    HANDLE (*create_event_w)(void*, LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCWSTR);
    LONG (*initialize_critical_section)(void*, CRITICAL_SECTION*);
    void (*initialize_srw_lock)(void*, SRWLOCK*);
};

// All dependencies must be present, as at the original native call boundary.
// CreateEventW NULL and any returned NTSTATUS are deliberately NOT rejected.
// Existing live objects must be torn down by their owning lifecycle before
// this one-shot initializer is invoked again, as in the original program.
void initialize(State& state, const InitializationApi& api);

// Real Windows implementation, not a mock; imports ntdll RtlInitialize*.
void initialize_windows(State& state);

} // namespace neptune::position_sharing
