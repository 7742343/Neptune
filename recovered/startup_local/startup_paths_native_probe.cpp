#include "startup_paths.hpp"
#include <windows.h>
#include <array>
#include <iostream>

namespace S = neptune::startup_local;
namespace fs = std::filesystem;

int main() {
    // Query only this test executable. Never change the working or DLL directory.
    S::Paths paths;
    fs::path package;
    if (S::query_windows_paths(paths, package) != S::PathStatus::ready) {
        std::cerr << "Failed to query the native package path\n";
        return 1;
    }
    std::array<wchar_t, 32768> image{};
    const auto length = GetModuleFileNameW(nullptr, image.data(), static_cast<DWORD>(image.size()));
    if (!length || length >= image.size()) return 2;
    const fs::path module(image.data());
    if (!fs::equivalent(package, module.parent_path()) ||
        !fs::equivalent(fs::u8path(paths.full_image_name), module) ||
        fs::u8path(paths.executable_directory) != package ||
        fs::u8path(paths.executable_basename()) != fs::u8path(paths.full_image_name).filename()) {
        std::cerr << "Native UTF-16 and UTF-8 paths disagree\n";
        return 3;
    }
    std::array<char, MAX_PATH> windows{};
    const auto size = GetWindowsDirectoryA(windows.data(), static_cast<UINT>(windows.size()));
    if (!size || size >= windows.size() ||
        paths.runtime_directory != (fs::path(windows.data()).parent_path() / "Neptune").string()) {
        std::cerr << "Unexpected runtime directory\n";
        return 4;
    }
    std::cout << "Native package, executable and runtime paths passed\n";
}
