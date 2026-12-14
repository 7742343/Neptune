// Verification only: execute the retained original PNG routines INSIDE EB3.
// Does not start the original application, its entry point, login, or networking.
// Only standard CRT allocation/copy/string boundaries are redirected.
#include <windows.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) { throw std::runtime_error("Missing input"); }
    return {(std::istreambuf_iterator<char>(input)), {}};
}
void redirect(std::uint8_t* image, std::size_t rva, std::uintptr_t address) {
    // mov rax, imm64; jmp rax. This is a test-boundary redirect only.
    const std::uint8_t prefix[]{0x48, 0xb8}, suffix[]{0xff, 0xe0};
    std::memcpy(image + rva, prefix, 2);
    std::memcpy(image + rva + 2, &address, 8);
    std::memcpy(image + rva + 10, suffix, 2);
}
}
int main(int argc, char** argv) {
    try {
        char hostname[256]{}; DWORD length = sizeof(hostname);
        if (!GetComputerNameA(hostname, &length) || std::strcmp(hostname, "PC-20260922EB3") != 0) {
            throw std::runtime_error("Verified EB3 only; never run on host");
        }
        if (argc != 5) { throw std::runtime_error("Usage: original_png_probe mapped-image root list.txt new-output-directory"); }
        const auto bytes = read(argv[1]);
        if (bytes.size() != 38715392) { throw std::runtime_error("Original image length mismatch"); }
        auto* image = static_cast<std::uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(0x140000000ull),
                       bytes.size(), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!image) { throw std::runtime_error("Original fixed image address unavailable"); }
        std::memcpy(image, bytes.data(), bytes.size());
        redirect(image, 0xb46f0, reinterpret_cast<std::uintptr_t>(&std::malloc));
        redirect(image, 0xb4b84, reinterpret_cast<std::uintptr_t>(&std::calloc));
        redirect(image, 0xb4dd4, reinterpret_cast<std::uintptr_t>(&std::free));
        redirect(image, 0xb4e5c, reinterpret_cast<std::uintptr_t>(&std::realloc));
        redirect(image, 0x108f80, reinterpret_cast<std::uintptr_t>(&std::memcpy));
        redirect(image, 0x109620, reinterpret_cast<std::uintptr_t>(&std::memset));
        redirect(image, 0x109cb0, reinterpret_cast<std::uintptr_t>(&std::strcmp));
        redirect(image, 0x109d30, reinterpret_cast<std::uintptr_t>(&std::strlen));
        DWORD old = 0;
        if (!VirtualProtect(image, bytes.size(), PAGE_EXECUTE_READ, &old) ||
            !FlushInstructionCache(GetCurrentProcess(), image, bytes.size())) { throw std::runtime_error("Original mapping protection"); }
        using Decode = std::uint8_t* (*)(const std::uint8_t*, std::uint32_t, std::uint32_t*, std::uint32_t*);
        const auto decode = reinterpret_cast<Decode>(image + 0xaf8c0);
        const std::filesystem::path root(argv[2]), output(argv[4]);
        if (!std::filesystem::create_directory(output)) { throw std::runtime_error("Output must be new"); }
        std::ifstream list(argv[3]);
        if (!list) { throw std::runtime_error("List missing"); }
        std::ofstream metadata(output / "results.tsv");
        std::string name;
        std::size_t ordinal = 0;
        while (std::getline(list, name)) {
            if (!name.empty() && name.back() == '\r') { name.pop_back(); }
            if (name.empty()) { continue; }
            const auto png = read(root / name);
            if (png.size() > 0xffffffffu) { throw std::runtime_error("PNG too long"); }
            std::uint32_t width = 0, height = 0;
            auto* rgba = decode(png.data(), static_cast<std::uint32_t>(png.size()), &width, &height);
            const auto size = std::size_t(width) * height * 4;
            metadata << ordinal << '\t' << name << '\t' << (rgba ? 1 : 0) << '\t' << width << '\t' << height << '\t' << size << '\n';
            if (rgba) {
                std::ofstream pixels(output / (std::to_string(ordinal) + ".rgba"), std::ios::binary);
                pixels.write(reinterpret_cast<const char*>(rgba), static_cast<std::streamsize>(size));
                std::free(rgba);
                if (!pixels) { throw std::runtime_error("Original RGBA write failed"); }
            }
            ++ordinal;
            metadata.flush();
        }
        VirtualFree(image, 0, MEM_RELEASE);
        if (!metadata) { throw std::runtime_error("Original metadata write failed"); }
        std::cout << "{\"original_instruction_cases\":" << ordinal << ",\"CRT_boundary_redirects\":8}\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "original_png_probe: " << e.what() << '\n'; return 1; }
}
