// Test-only ABI for verify_paths.py. All directory operations are recorded in memory.
#include "startup_paths.hpp"
#include <cstring>

namespace {
namespace S = neptune::startup_local;
struct Fixture {
    const char* image;
    const char* expanded;
    const char* windows;
    std::uint32_t flags;
    std::uint32_t* events;
    std::uint32_t* count;

    void record(std::uint32_t id) { events[(*count)++] = id; }

    std::uint32_t respond(std::uint32_t id, const char* text, char* out, std::uint32_t capacity) {
        record(id);
        if (!text || (flags & (1u << id))) return 0;
        const auto length = std::strlen(text);
        if (length >= capacity || (flags & (32u << id))) return capacity;
        // Optional malformed results: omit the NUL or overstate the length.
        const bool unterminated = (flags & (256u << id)) != 0;
        std::memcpy(out, text, length + (unterminated ? 0 : 1));
        return static_cast<std::uint32_t>(length) + ((flags & (2048u << id)) ? 1u : 0u);
    }
};
bool image(void* user, char* out, std::uint32_t* size) {
    auto& f = *static_cast<Fixture*>(user);
    *size = f.respond(1, f.image, out, *size);
    return *size != 0;
}
std::uint32_t expand(void* user, const char* path, char* out, std::uint32_t capacity) {
    auto& f = *static_cast<Fixture*>(user);
    if (std::strcmp(path, f.image)) return 0;
    return f.respond(2, f.expanded, out, capacity);
}
std::uint32_t system_path(void* user, char* out, std::uint32_t capacity) {
    auto& f = *static_cast<Fixture*>(user);
    return f.respond(3, f.windows, out, capacity);
}
bool exists(void* user, const char*) {
    auto& f = *static_cast<Fixture*>(user);
    f.record(4);
    return (f.flags & 1) != 0;
}
bool create(void* user, const char*) {
    auto& f = *static_cast<Fixture*>(user);
    f.record(5);
    return !(f.flags & 16);
}
bool set_directory(void* user, const char*) {
    auto& f = *static_cast<Fixture*>(user);
    f.record(6);
    return !(f.flags & 32);
}
} // namespace

// out: four 260-byte strings. events: space for six callback IDs.
extern "C" __declspec(dllexport) std::uint32_t startup_paths_probe(
    const char* name, const char* expanded, const char* windows, std::uint32_t flags,
    char* out, std::uint32_t* events, std::uint32_t* count) {
    if (!out || !events || !count) return static_cast<std::uint32_t>(S::PathStatus::invalid_path);
    *count = 0;
    Fixture f{name, expanded, windows, flags, events, count};
    const S::PathApi api{&f, image, expand, system_path, exists, create, set_directory};
    S::Paths paths{"old\\old.exe", "old", "old-data", 4};
    const auto status = S::query_paths(api, paths);
    if (status == S::PathStatus::ready) S::install_runtime_directory(paths, api);
    for (const char* value : {paths.full_image_name.c_str(), paths.executable_directory.c_str(),
                              paths.executable_basename(), paths.runtime_directory.c_str()}) {
        std::memcpy(out, value, std::strlen(value) + 1);
        out += 260;
    }
    return static_cast<std::uint32_t>(status);
}
