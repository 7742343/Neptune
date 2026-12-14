#include "startup_environment.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <vector>

using namespace neptune::recovered;
namespace {
std::string hex(const void* data, std::size_t n) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    constexpr char digit[] = "0123456789abcdef";
    std::string out;
    for (std::size_t i = 0; i != n; ++i) {
        out += digit[p[i] >> 4U]; out += digit[p[i] & 15U];
    }
    return out;
}
std::string area_name(RegistryArea area) { return area == RegistryArea::neptune ? "N" : "M"; }
struct Model {
    unsigned variant;
    unsigned attributes_count = 0;
    std::map<std::string, std::vector<std::uint8_t>> values;
    std::vector<std::string> events;
    std::vector<std::string> paths;
};
std::uint32_t attributes(void* ptr, const char* path) {
    auto& m = *static_cast<Model*>(ptr); m.paths.emplace_back(path);
    const auto bit = m.attributes_count++;
    return (m.variant & (1U << bit)) != 0U ? 0x20U : UINT32_MAX;
}
std::int32_t get_binary(void* ptr, RegistryArea area, const char* key, void* data, std::uint32_t* n) {
    auto& m = *static_cast<Model*>(ptr);
    m.events.push_back("get:" + area_name(area) + ":" + key + (data ? ":data" : ":size"));
    const auto it = m.values.find(key);
    if (it == m.values.end()) return 2;
    const auto capacity = *n; *n = static_cast<std::uint32_t>(it->second.size());
    if (!data) return 0;
    if (capacity < *n) return 234;
    std::memcpy(data, it->second.data(), *n);
    return 0;
}
std::int32_t set_binary(void* ptr, RegistryArea area, const char* key, const void*, std::uint32_t n) {
    auto& m = *static_cast<Model*>(ptr);
    m.events.push_back("set:" + area_name(area) + ":" + key + ":" + std::to_string(n));
    return m.variant == 0U ? 5 : 0;
}
std::int32_t delete_value(void* ptr, RegistryArea area, const char* key) {
    auto& m = *static_cast<Model*>(ptr);
    m.events.push_back("delete:" + area_name(area) + ":" + key);
    return m.variant == 0U ? 2 : 0;
}
std::uintptr_t create_thread(void* ptr) {
    auto& m = *static_cast<Model*>(ptr); m.events.emplace_back("thread");
    return m.variant == 0U ? 0 : 0x123456U;
}
void close_thread(void* ptr, std::uintptr_t handle) {
    auto& m = *static_cast<Model*>(ptr); m.events.push_back("close:" + std::to_string(handle));
}
void add_string(Model& m, const char* key, const char* value) {
    m.values[key] = std::vector<std::uint8_t>(value, value + std::strlen(value) + 1U);
}
void print_list(const char* key, const std::vector<std::string>& values, bool as_hex = false) {
    std::cout << ",\"" << key << "\":[";
    bool first = true;
    for (const auto& value : values) {
        if (!first) std::cout << ',';
        first = false;
        std::cout << '"' << (as_hex ? hex(value.data(), value.size()) : value) << '"';
    }
    std::cout << ']';
}
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const bool files = std::string(argv[1]) == "files";
    if (!files && std::string(argv[1]) != "login") return 2;
    for (unsigned variant = 0; variant != (files ? 8U : 12U); ++variant) {
        Model model{}; model.variant = variant;
        StartupEnvironment env{&model, attributes, get_binary, set_binary, delete_value, create_thread, close_thread};
        std::cout << "{\"variant\":" << variant;
        if (files) {
            const auto flags = detect_startup_files_inferred(env, "C:\\Neptune");
            std::cout << ",\"custom\":" << flags.custom_file << ",\"test\":" << flags.test_file;
            print_list("paths_hex", model.paths, true);
        } else {
            if ((variant & 1U) != 0U) {
                add_string(model, "username", "model_user"); add_string(model, "password", "model_password");
            }
            if ((variant & 2U) != 0U) add_string(model, "machine_code", "MODEL123");
            if (variant == 4U) {
                model.values["username"] = {0x80, 0xff, 0};
                model.values["password"] = {0xc3, 0xa9, 0};
            }
            if (variant == 5U) {
                model.values["machine_code"] = std::vector<std::uint8_t>(64U, 'M');
                model.values["machine_code"].back() = 0;
            }
            if (variant == 6U) {
                model.values["username"] = {'a','b',0x80,'Z',0};
                model.values["password"] = {'h','i',0xc3,0xa9,'t','h','e','r','e',0};
            }
            if (variant == 7U) {
                model.values["username"] = {'a',1,' ',0x7f,'Z',0};
                model.values["password"] = {0x7f,'Q',0};
            }
            if (variant == 8U) {
                model.values["username"] = std::vector<std::uint8_t>(32U,'A');
                model.values["password"] = std::vector<std::uint8_t>(32U,'Z');
                model.values["username"].back()=0; model.values["password"].back()=0;
                model.values["machine_code"] = {0};
            }
            if (variant == 9U) {
                model.values["username"] = {0xe9,'x','y',0};
                model.values["password"] = {'p','r','e','f','i','x',0xff,'t','a','i','l',0};
                model.values["machine_code"] = std::vector<std::uint8_t>(32U,'M');
                model.values["machine_code"].back()=0;
            }
            if (variant == 10U) {
                auto& u=model.values["username"];u.resize(32U);
                for(unsigned i=0;i<31U;++i) { u[i]=static_cast<std::uint8_t>(i+1U); }
                u[31]=0;
                model.values["password"] = {1,'A',0};
            }
            if (variant == 11U) {
                model.values["username"] = {' ',0x7f,'~',0};
                model.values["password"] = {'a','b',0x80,0};
            }
            LoginCacheState state;
            std::memset(&state, 0xcc, sizeof(state));
            std::uint32_t random = UINT32_C(0x4662c07b);
            initialize_login_cache_inferred(env, state, random);
            std::cout << ",\"random\":" << random << ",\"length\":" << unsigned(state.machine_code_length)
                      << ",\"status_a\":" << unsigned(state.status_a) << ",\"status_b\":" << unsigned(state.status_b);
            std::cout << ",\"username\":\"" << hex(state.username.data(), state.username.size()) << '"';
            std::cout << ",\"password\":\"" << hex(state.password.data(), state.password.size()) << '"';
            std::cout << ",\"machine\":\"" << hex(state.machine_code.data(), state.machine_code.size()) << '"';
            std::cout << ",\"username_wide\":\"" << hex(state.username_wide.data(), sizeof(state.username_wide)) << '"';
            std::cout << ",\"password_wide\":\"" << hex(state.password_wide.data(), sizeof(state.password_wide)) << '"';
            std::vector<std::string> narrow, wide;
            for (const auto& b : state.other_narrow) narrow.push_back(hex(b.data(), b.size()));
            for (const auto& b : state.other_wide) wide.push_back(hex(b.data(), sizeof(b)));
            print_list("other_narrow", narrow); print_list("other_wide", wide);
            print_list("events", model.events);
        }
        std::cout << "}\n";
    }
}
