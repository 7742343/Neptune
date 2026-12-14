#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace neptune::recovered {
// Names and storage organization are inferred, not recovered author symbols.
enum class RegistryArea { neptune, microsoft };
struct StartupEnvironment {
    void* context;
    std::uint32_t (*attributes)(void*, const char*);
    std::int32_t (*get_binary)(void*, RegistryArea, const char*, void*, std::uint32_t*);
    std::int32_t (*set_binary)(void*, RegistryArea, const char*, const void*, std::uint32_t);
    std::int32_t (*delete_value)(void*, RegistryArea, const char*);
    std::uintptr_t (*create_background_thread)(void*);
    void (*close_thread_handle)(void*, std::uintptr_t);
};
struct StartupFileFlags {
    bool custom_file;
    bool test_file;
};
// Only the file-probe portion of protected gap 1. Does not implement its process/address word update.
StartupFileFlags detect_startup_files_inferred(const StartupEnvironment&, const std::string& directory);

// Native helpers 0xB235C/0xB2580: two queries, optional exact-size check.
bool read_binary_setting_inferred(const StartupEnvironment&, RegistryArea, const char* name,
                                 void* output, std::uint32_t capacity, bool exact_size);
bool write_binary_setting_inferred(const StartupEnvironment&, RegistryArea, const char* name,
                                  const void* data, std::uint32_t size);
// Native 0xB4E40, caller-owned state replacing the original global.
std::uint32_t next_random_word_inferred(std::uint32_t& state) noexcept;

struct LoginCacheState {
    std::uint8_t status_a;
    std::uint8_t status_b;
    std::array<std::uint8_t, 32> username;
    std::array<std::uint8_t, 32> password;
    std::array<std::uint8_t, 32> machine_code;
    std::uint8_t machine_code_length;
    std::array<std::array<std::uint8_t, 32>, 4> other_narrow;
    std::array<std::uint16_t, 32> username_wide;
    std::array<std::uint16_t, 32> password_wide;
    std::array<std::array<std::uint16_t, 32>, 5> other_wide;
};
// Reconstructed protected gap 2 data/call flow. The worker body is NOT supplied
// by this module: create_background_thread must be bound by the real caller.
// Domain: successful registry text is NUL-terminated within its 32-byte buffer.
// Existing buffer tails are intentionally preserved.
void initialize_login_cache_inferred(const StartupEnvironment&, LoginCacheState&, std::uint32_t& random_state);
} // namespace neptune::recovered
