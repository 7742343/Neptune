#include "position_sharing_init.hpp"
#include <cstring>
#include <limits>

namespace neptune::position_sharing {
namespace {

// The original writes several packed groups crossing individual fields.
// memcpy preserves their exact width without unaligned C++ pointer aliasing.
template<class T>
void store_config(SharingConfiguration& config, std::size_t offset, T value) {
    std::memcpy(reinterpret_cast<unsigned char*>(&config) + offset, &value, sizeof value);
}

void clear_control(BufferControl& control) {
    control.word_0 = 0;
    control.word_1 = -1;
    control.word_2 = 0;
    control.word_3 = 0;
}

} // namespace

void initialize(State& state, const InitializationApi& api) {
    // RVA 0x1E1A1: [0x296840, 0x29F988), exactly 0x9148 bytes.
    api.fill_memory(api.context, &state, 0, state_size);
    state.connection_state = 0;
    state.socket = std::numeric_limits<std::uint64_t>::max();
    state.thread_handle = nullptr;

    // RVA 0x1E1CE is memory XCHG, not a plain assignment.
    (void)InterlockedExchange(&state.update_period_inferred, 30);

    store_config<std::uint32_t>(state.config, 0x00, 0x01010101u);
    store_config<std::uint16_t>(state.config, 0x04, 0x0101u);
    state.config.draw_info_color = 0xEF7Bu;
    state.config.permission_mask = 0;
    store_config<std::uint32_t>(state.config, 0x06, 0x00500100u);
    state.config.minimap_team_icon = 1;
    store_config<std::uint32_t>(state.config, 0x0C, 0x00640050u);
    // Startup distance is 1500, not the 500 written by another defaults menu.
    store_config<std::uint32_t>(state.config, 0x10, 0x05DCF700u);
    state.config.draw_name = 1;
    store_config<std::uint32_t>(state.config, 0x16, 0x000A000Cu);
    state.ui_source.connection_status = 0;
    clear_control(state.control_297674);

    // RVA 0x1E251: unnamed, nonsignalled, auto-reset event, no inheritance.
    const HANDLE event = api.create_event_w(api.context, nullptr, FALSE, FALSE, nullptr);
    state.value_29F770 = 0;
    state.wake_event = event; // Preserve NULL result; original does not branch.
    clear_control(state.control_29980C);
    clear_control(state.control_2998FC);
    const std::uint16_t clear_status_flags = 0;
    std::memcpy(&state.ui_source.description_enabled, &clear_status_flags, 2);

    // RVA 0x1E2B3: repeated zeroing is intentional and remains in this order.
    api.fill_memory(api.context, state.lookup_buckets.data(), 0, 0x800);
    state.ui_buffer_selector = 0;
    state.ui_reader_gate = 0;
    (void)api.initialize_critical_section(api.context, &state.critical_section);

    // RVA 0x1E2DD tail-call. The captured export address has three aliases;
    // the consumer of state.lock identifies this call as SRWLOCK initialization.
    // This local interpretation does not rename the shared import slot globally.
    api.initialize_srw_lock(api.context, &state.lock);
}

} // namespace neptune::position_sharing
