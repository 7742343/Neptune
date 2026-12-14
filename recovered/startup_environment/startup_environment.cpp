#include "startup_environment.hpp"

namespace neptune::recovered {
StartupFileFlags detect_startup_files_inferred(const StartupEnvironment& env,
                                               const std::string& directory) {
    const bool test = env.attributes(env.context, (directory + "\\TEST\\test.txt").c_str()) != UINT32_MAX;
    std::string custom = directory + "\\custom.txt";
    bool found = env.attributes(env.context, custom.c_str()) != UINT32_MAX;
    if (!found) {
        custom += ".txt"; // The original really checks custom.txt.txt.
        found = env.attributes(env.context, custom.c_str()) != UINT32_MAX;
    }
    return {found, test};
}

bool read_binary_setting_inferred(const StartupEnvironment& env, RegistryArea area,
                                 const char* name, void* output, std::uint32_t capacity,
                                 bool exact_size) {
    std::uint32_t size = 0;
    if (env.get_binary(env.context, area, name, nullptr, &size) != 0) return false;
    if (exact_size ? size != capacity : size > capacity) return false;
    size = capacity;
    if (env.get_binary(env.context, area, name, output, &size) != 0) return false;
    return !exact_size || size == capacity;
}

bool write_binary_setting_inferred(const StartupEnvironment& env, RegistryArea area,
                                  const char* name, const void* data, std::uint32_t size) {
    return env.set_binary(env.context, area, name, data, size) == 0;
}

std::uint32_t next_random_word_inferred(std::uint32_t& state) noexcept {
    state = state * UINT32_C(0x41c64e6d) + UINT32_C(0x3039);
    return (state >> 16U) | (state << 16U);
}

namespace {
void widen_printable_bytes(const std::array<std::uint8_t, 32>& input,
                          std::array<std::uint16_t, 32>& output) {
    std::size_t i = 0, j = 0;
    // Original: skip signed-negative byte AND its following byte; otherwise
    // retain only ASCII 0x20..0x7e. This is neither UTF-8 nor ANSI decoding.
    // Stay within the supplied buffer; original over-read behavior is excluded.
    while (i < input.size() && input[i] != 0U) {
        const auto byte = input[i];
        if (byte >= 0x80U) { i += 2U; continue; }
        if (byte >= 0x20U && byte <= 0x7eU && j < output.size() - 1U) {
            output[j++] = byte;
        }
        ++i;
    }
    output[j] = 0;
}
}

void initialize_login_cache_inferred(const StartupEnvironment& env, LoginCacheState& state,
                                    std::uint32_t& random_state) {
    state.status_a = 0;
    state.status_b = 0;
    const auto thread = env.create_background_thread(env.context);
    env.close_thread_handle(env.context, thread); // Also called after creation failure.
    env.delete_value(env.context, RegistryArea::neptune, "key");
    if (!read_binary_setting_inferred(env, RegistryArea::neptune, "username",
                                     state.username.data(), 32U, false)) state.username[0] = 0;
    if (!read_binary_setting_inferred(env, RegistryArea::neptune, "password",
                                     state.password.data(), 32U, false)) state.password[0] = 0;
    if (!read_binary_setting_inferred(env, RegistryArea::microsoft, "machine_code",
                                     state.machine_code.data(), 32U, false)) {
        const std::uint32_t value = next_random_word_inferred(random_state);
        constexpr char digits[] = "0123456789ABCDEF";
        for (unsigned i = 0; i != 8U; ++i) {
            state.machine_code[i] = static_cast<std::uint8_t>(digits[(value >> (28U - 4U * i)) & 15U]);
        }
        state.machine_code[8] = 0;
        state.machine_code_length = 8;
        write_binary_setting_inferred(env, RegistryArea::microsoft, "machine_code", state.machine_code.data(), 9U);
        write_binary_setting_inferred(env, RegistryArea::neptune, "machine_code", state.machine_code.data(), 9U);
    } else {
        std::size_t length = 0;
        while (length < 32U && state.machine_code[length] != 0U) ++length;
        state.machine_code_length = static_cast<std::uint8_t>(length);
    }
    for (auto& buffer : state.other_narrow) buffer[0] = 0;
    widen_printable_bytes(state.username, state.username_wide);
    widen_printable_bytes(state.password, state.password_wide);
    for (auto& buffer : state.other_wide) buffer[0] = 0;
}
} // namespace neptune::recovered
