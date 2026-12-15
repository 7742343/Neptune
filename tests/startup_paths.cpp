#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

extern "C" __declspec(dllimport) std::uint32_t startup_paths_probe(
    const char*, const char*, const char*, std::uint32_t, char*, std::uint32_t*, std::uint32_t*);

namespace {
using Strings = std::array<std::string, 4>;
using Events = std::vector<std::uint32_t>;
const Strings old{"old\\old.exe", "old", "old.exe", "old-data"};
const std::string name = R"(D:\TEST~1\APP.EXE)";
const std::string full = R"(D:\Test Data\app.exe)";
const std::string system_path = R"(C:\Windows)";

bool check(const std::string& image, const std::string& expanded, const std::string& windows,
           std::uint32_t flags, std::uint32_t status, const Strings& expected, const Events& calls) {
    std::array<char, 4 * 260> data{};
    std::array<std::uint32_t, 16> events{};
    std::uint32_t count = 0;
    const auto result = startup_paths_probe(image.c_str(), expanded.c_str(), windows.c_str(), flags,
                                            data.data(), events.data(), &count);
    const Strings actual{data.data(), data.data()+260, data.data()+520, data.data()+780};
    if (result == status && expected == actual && count == calls.size() &&
        calls == Events(events.begin(), events.begin()+count)) return true;
    std::cerr << "Path case failed for " << expanded << ", flags=" << flags
              << ", status=" << result << ", calls=" << count << '\n';
    return false;
}
} // namespace

int main() {
    const Events create{1,2,3,4,5,6}, present{1,2,3,4,6};
    for (auto flag : {0u, 1u, 16u, 32u, 48u, 49u}) {
        if (!check(name, full, system_path, flag, 0,
                   {full, R"(D:\Test Data)", "app.exe", R"(C:\Neptune)"}, flag & 1 ? present : create)) return 1;
    }
    const std::string unc = R"(\\server\share\app.exe)";
    if (!check(unc, unc, R"(Z:\nested\Windows)", 0, 0,
               {unc, R"(\\server\share)", "app.exe", R"(Z:\nested\Neptune)"}, create)) return 2;
    if (!check(name, R"(D:\app.exe)", system_path, 0, 0,
               {R"(D:\app.exe)", "D:", "app.exe", R"(C:\Neptune)"}, create)) return 3;
    const std::string leaf(256, 'x');
    const auto boundary = "D:\\" + leaf;
    if (!check(boundary, boundary, system_path, 0, 0,
               {boundary, "D:", leaf, R"(C:\Neptune)"}, create)) return 4;
    for (auto fault : {1u, 32u, 256u, 2048u}) {
        for (std::uint32_t stage = 1; stage <= 3; ++stage) {
            if (!check(name, full, system_path, fault << stage, stage, old,
                       Events(create.begin(), create.begin()+stage))) return 5;
        }
    }
    if (!check("", full, system_path, 0, 1, old, {1}) ||
        !check(name, boundary+"x", system_path, 0, 2, old, {1,2}) ||
        !check(name, "app.exe", system_path, 0, 4, old, {1,2}) ||
        !check(name, "D:\\", system_path, 0, 4, old, {1,2}) ||
        !check(name, full, "Windows", 0, 4, old, {1,2,3}) ||
        !check(name, full, std::string(252, 'w')+"\\W", 0, 4, old, {1,2,3})) return 6;
}
