#include "position_sharing_init.hpp"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace ps = neptune::position_sharing;
namespace {
struct GuardedState {
    std::array<std::uint8_t, 64> before;
    ps::State state;
    std::array<std::uint8_t, 64> after;
};
static_assert(offsetof(GuardedState, state) == 64);
static_assert(offsetof(GuardedState, after) == 64 + ps::state_size);
static_assert(sizeof(GuardedState) == ps::state_size + 128);

void pattern(std::uint8_t* output, std::size_t length, unsigned kind, std::uint32_t seed) {
    if (kind == 1) {
        std::memset(output, static_cast<unsigned char>(seed), length);
        return;
    }
    std::uint32_t x = seed ? seed : 0x6D2B79F5u;
    for (std::size_t i = 0; i < length; ++i) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        output[i] = static_cast<std::uint8_t>(x);
    }
}

struct Model {
    GuardedState* guarded;
    std::ofstream* binary;
    std::uint64_t event;
    std::uint32_t status;
    std::uint32_t cs_seed;
    std::vector<std::string> events;
    std::size_t snapshots = 0;
    std::ptrdiff_t offset(const void* p) const {
        return static_cast<const unsigned char*>(p) -
               reinterpret_cast<const unsigned char*>(&guarded->state);
    }
    void snapshot() {
        binary->write(reinterpret_cast<const char*>(guarded), sizeof *guarded);
        if (!*binary) throw std::runtime_error("Cannot write snapshot");
        ++snapshots;
    }
    void record(const std::string& event_json) {
        events.push_back(event_json);
        snapshot();
    }
};

void* model_fill(void* context, void* destination, int value, std::size_t size) {
    auto& m = *static_cast<Model*>(context);
    m.record("{\"name\":\"memset\",\"offset\":" + std::to_string(m.offset(destination)) +
             ",\"value\":" + std::to_string(value) + ",\"size\":" + std::to_string(size) + "}");
    return std::memset(destination, value, size);
}
HANDLE model_event(void* context, LPSECURITY_ATTRIBUTES attributes, BOOL manual,
                   BOOL initial, LPCWSTR name) {
    auto& m = *static_cast<Model*>(context);
    m.record("{\"name\":\"CreateEventW\",\"attributes\":" +
             std::to_string(reinterpret_cast<std::uintptr_t>(attributes)) +
             ",\"manual_reset\":" + std::to_string(manual) +
             ",\"initial_state\":" + std::to_string(initial) +
             ",\"event_name\":" + std::to_string(reinterpret_cast<std::uintptr_t>(name)) + "}");
    return reinterpret_cast<HANDLE>(m.event);
}
LONG model_cs(void* context, CRITICAL_SECTION* section) {
    auto& m = *static_cast<Model*>(context);
    m.record("{\"name\":\"RtlInitializeCriticalSection\",\"offset\":" +
             std::to_string(m.offset(section)) + "}");
    pattern(reinterpret_cast<std::uint8_t*>(section), sizeof *section, 0, m.cs_seed);
    LONG signed_status;
    std::memcpy(&signed_status, &m.status, sizeof signed_status);
    return signed_status;
}
void model_srw(void* context, SRWLOCK* lock) {
    auto& m = *static_cast<Model*>(context);
    m.record("{\"name\":\"RtlInitializeSRWLock\",\"offset\":" +
             std::to_string(m.offset(lock)) + "}");
    std::memset(lock, 0, sizeof *lock);
}

void run_models(const char* input_path, const char* json_path, const char* binary_path) {
    std::ifstream input(input_path);
    std::ofstream json(json_path, std::ios::binary);
    std::ofstream binary(binary_path, std::ios::binary);
    if (!input || !json || !binary) throw std::runtime_error("Cannot open model inputs/outputs");
    std::string id;
    unsigned kind;
    std::uint32_t seed, status, cs_seed;
    std::uint64_t event;
    std::size_t cases = 0;
    while (input >> id >> std::hex >> kind >> seed >> event >> status >> cs_seed) {
        GuardedState guarded;
        pattern(reinterpret_cast<std::uint8_t*>(&guarded), sizeof guarded, kind, seed);
        const auto binary_offset = binary.tellp();
        Model model{&guarded, &binary, event, status, cs_seed, {}, 0};
        const ps::InitializationApi api{&model, model_fill, model_event, model_cs, model_srw};
        ps::initialize(guarded.state, api);
        model.snapshot();
        json << "{\"id\":\"" << id << "\",\"snapshot_offset\":" << binary_offset
             << ",\"snapshot_size\":" << sizeof guarded << ",\"snapshots\":" << model.snapshots
             << ",\"events\":[";
        for (std::size_t i = 0; i < model.events.size(); ++i) {
            if (i) json << ',';
            json << model.events[i];
        }
        json << "]}\n";
        ++cases;
    }
    if (!input.eof() || cases == 0) throw std::runtime_error("Invalid or empty model input");
    std::cout << "model_cases=" << cases << '\n';
}

bool run_windows_smoke(const char* output) {
    GuardedState g;
    pattern(reinterpret_cast<std::uint8_t*>(&g), sizeof g, 1, 0xA7);
    ps::initialize_windows(g.state);
    std::vector<std::pair<std::string, bool>> checks;
    const auto check = [&](std::string name, bool passed) {
        checks.emplace_back(std::move(name), passed);
    };
    check("before_guard", std::all_of(g.before.begin(), g.before.end(), [](auto x){return x == 0xA7;}));
    check("after_guard_including_29F988", std::all_of(g.after.begin(), g.after.end(), [](auto x){return x == 0xA7;}));
    check("event_created", g.state.wake_event != nullptr);
    if (g.state.wake_event) {
        DWORD flags = ~0u;
        check("event_not_inherited", GetHandleInformation(g.state.wake_event, &flags) &&
              !(flags & HANDLE_FLAG_INHERIT));
        check("event_initially_nonsignalled", WaitForSingleObject(g.state.wake_event, 0) == WAIT_TIMEOUT);
        check("event_signal", SetEvent(g.state.wake_event) != FALSE);
        check("event_wait_consumes_signal", WaitForSingleObject(g.state.wake_event, 0) == WAIT_OBJECT_0);
        check("event_auto_reset", WaitForSingleObject(g.state.wake_event, 0) == WAIT_TIMEOUT);
    }
    const BOOL entered = TryEnterCriticalSection(&g.state.critical_section);
    check("critical_section_usable", entered != FALSE);
    if (entered) LeaveCriticalSection(&g.state.critical_section);
    const BOOLEAN exclusive = TryAcquireSRWLockExclusive(&g.state.lock);
    check("srw_exclusive_usable", exclusive != FALSE);
    if (exclusive) ReleaseSRWLockExclusive(&g.state.lock);
    const BOOLEAN shared = TryAcquireSRWLockShared(&g.state.lock);
    check("srw_shared_usable", shared != FALSE);
    if (shared) ReleaseSRWLockShared(&g.state.lock);
    check("atomic_default_30", InterlockedCompareExchange(&g.state.update_period_inferred, 0, 0) == 30);
    check("startup_draw_distance_1500", g.state.config.draw_distance == 1500);
    check("socket_sentinel", g.state.socket == UINT64_MAX);
    check("thread_handle_null", g.state.thread_handle == nullptr);
    check("three_buffer_sentinels", g.state.control_297674.word_1 == -1 &&
          g.state.control_29980C.word_1 == -1 && g.state.control_2998FC.word_1 == -1);
    check("buckets_zero", std::all_of(g.state.lookup_buckets.begin(), g.state.lookup_buckets.end(),
                                      [](auto x){return x == 0;}));
    DeleteCriticalSection(&g.state.critical_section);
    if (g.state.wake_event) check("event_closed", CloseHandle(g.state.wake_event) != FALSE);
    const bool passed = std::all_of(checks.begin(), checks.end(), [](const auto& x){return x.second;});
    std::ofstream json(output, std::ios::binary);
    if (!json) throw std::runtime_error("Cannot write Windows smoke result");
    json << "{\"status\":\"" << (passed ? "PASS" : "FAIL")
         << "\",\"scope\":\"Real Windows event/critical-section/SRW adapter, test-owned objects only\",\"checks\":[";
    for (std::size_t i = 0; i < checks.size(); ++i) {
        if (i) json << ',';
        json << "{\"name\":\"" << checks[i].first << "\",\"passed\":"
             << (checks[i].second ? "true" : "false") << '}';
    }
    json << "]}\n";
    return passed;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 5 && std::string(argv[1]) == "--models") {
            run_models(argv[2], argv[3], argv[4]);
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--windows-smoke") {
            return run_windows_smoke(argv[2]) ? 0 : 2;
        }
        std::cerr << "--models input.txt output.jsonl snapshots.bin | --windows-smoke output.json\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 3;
    }
}
