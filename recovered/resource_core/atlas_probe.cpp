#include "atlas_cpu.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>

using namespace neptune::resource_core;
namespace {
struct ThrowingPolicy final : FailurePolicy {
    void fail(const Failure& value) override { throw FailureException(value); }
};

void check(bool condition, const char* message) { if (!condition) { throw std::runtime_error(message); } }
void write_bytes(const std::string& path, const void* data, std::size_t size) {
    std::ofstream out(path, std::ios::binary);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    check(static_cast<bool>(out), "Cannot write probe output");
}
BitmapAtlasAllocator::Words read_state(const char* path) {
    std::ifstream input(path, std::ios::binary);
    check(static_cast<bool>(input), "Cannot open state input");
    const std::vector<char> bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    check(bytes.size() == BitmapAtlasAllocator::byte_size, "Atlas state must have exactly 0x8008 bytes");
    BitmapAtlasAllocator::Words words;
    std::memcpy(words.data(), bytes.data(), bytes.size());
    return words;
}
std::uint64_t number(std::istringstream& input, std::uint64_t maximum) {
    std::string text;
    check(static_cast<bool>(input >> text) && !text.empty() && text[0] != '-', "Invalid vector number");
    std::size_t consumed = 0;
    const auto value = std::stoull(text, &consumed, 0);
    check(consumed == text.size() && value <= maximum, "Vector outside declared type");
    return value;
}

struct CaptureUpload {
    AtlasPosition at;
    std::uint16_t width, height;
    std::uint32_t pitch;
    std::vector<std::uint8_t> pixels;
};
struct CpuAllocatorCaptureUpload final : AtlasBackend {
    BitmapAtlasAllocator allocator;
    std::vector<CaptureUpload> captures;
    CpuAllocatorCaptureUpload(FailurePolicy& failure, const BitmapAtlasAllocator::Words& state)
        : allocator(failure, state) {}
    AtlasPosition reserve(std::uint16_t width, std::uint16_t height) override {
        return allocator.reserve(width, height); // actual recovered allocator, not fixed coordinates
    }
    void upload(const RgbaUpload& request) override {
        captures.push_back({request.position, request.width, request.height, request.row_pitch,
            std::vector<std::uint8_t>(request.rgba, request.rgba + static_cast<std::size_t>(request.row_pitch) * request.height)});
    }
};

int reserve_vectors(const char* initial, const char* vectors, const char* trace_path, const char* final) {
    ThrowingPolicy failures;
    BitmapAtlasAllocator allocator(failures, read_state(initial));
    std::ifstream input(vectors);
    std::ofstream trace(trace_path);
    check(static_cast<bool>(input) && static_cast<bool>(trace), "Cannot open vectors/trace");
    std::string line;
    std::size_t step = 0;
    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#') { continue; }
        std::istringstream values(line);
        const auto width = static_cast<std::uint16_t>(number(values, 65535));
        const auto height = static_cast<std::uint16_t>(number(values, 65535));
        int x = -1, y = -1;
        Failure failure{static_cast<FailureKind>(0), 0, 0, 0};
        try { const auto pos = allocator.reserve(width, height); x = pos.x; y = pos.y; }
        catch (const FailureException& e) { failure = e.detail; }
        trace << "{\"step\":" << step++ << ",\"x\":" << x << ",\"y\":" << y
              << ",\"failure\":" << static_cast<int>(failure.kind) << ",\"rva\":" << failure.original_rva
              << ",\"fastfail\":" << failure.fastfail_code << "}\n";
    }
    const auto bytes = allocator.raw_bytes();
    write_bytes(final, bytes.data, bytes.size);
    check(static_cast<bool>(trace), "Trace write failed");
    std::cout << "{\"status\":\"COMPLETED\",\"steps\":" << step << "}\n";
    return 0;
}

int builtin(const char* initial, const std::string& prefix) {
    ThrowingPolicy failures;
    CpuAllocatorCaptureUpload backend(failures, read_state(initial));
    const auto metadata = load_builtin_atlas_pixels(backend);
    static_assert(sizeof(metadata) == 8 + 31 * 16);
    write_bytes(prefix + ".metadata.bin", &metadata, sizeof(metadata));
    const auto raw = backend.allocator.raw_bytes();
    write_bytes(prefix + ".bitmap.bin", raw.data, raw.size);
    std::ofstream trace(prefix + ".uploads.jsonl");
    for (std::size_t i = 0; i < backend.captures.size(); ++i) {
        const auto& c = backend.captures[i];
        write_bytes(prefix + ".upload-" + std::to_string(i) + ".rgba", c.pixels.data(), c.pixels.size());
        trace << "{\"x\":" << c.at.x << ",\"y\":" << c.at.y << ",\"width\":" << c.width
              << ",\"height\":" << c.height << ",\"pitch\":" << c.pitch << "}\n";
    }
    check(static_cast<bool>(trace), "Builtin trace write failed");
    std::cout << "{\"status\":\"COMPLETED\",\"uploads\":" << backend.captures.size() << "}\n";
    return 0;
}

int boxes(const char* vectors, const char* output) {
    std::ifstream input(vectors); std::ofstream trace(output);
    check(static_cast<bool>(input) && static_cast<bool>(trace), "Cannot open box vectors/trace");
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#') { continue; }
        std::istringstream row(line);
        const auto x = static_cast<std::uint16_t>(number(row, 65535));
        const auto y = static_cast<std::uint16_t>(number(row, 65535));
        const auto width = static_cast<std::uint32_t>(number(row, 0xffffffffu));
        const auto height = static_cast<std::uint32_t>(number(row, 0xffffffffu));
        const auto b = make_original_atlas_box(x, y, width, height);
        trace << '[' << b.left << ',' << b.top << ',' << b.front << ',' << b.right << ',' << b.bottom << ',' << b.back << "]\n";
    }
    check(static_cast<bool>(trace), "Box trace write failed");
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 6 && std::string(argv[1]) == "--reserve") { return reserve_vectors(argv[2], argv[3], argv[4], argv[5]); }
        if (argc == 4 && std::string(argv[1]) == "--builtin") { return builtin(argv[2], argv[3]); }
        if (argc == 4 && std::string(argv[1]) == "--box") { return boxes(argv[2], argv[3]); }
        if (argc == 4 && std::string(argv[1]) == "--clear") {
            ThrowingPolicy failures;
            BitmapAtlasAllocator allocator(failures, read_state(argv[2]));
            allocator.clear();
            const auto bytes = allocator.raw_bytes();
            write_bytes(argv[3], bytes.data, bytes.size);
            return 0;
        }
        std::cerr << "--reserve INITIAL VECTORS TRACE FINAL | --builtin INITIAL PREFIX | --box VECTORS OUTPUT\n";
        return 2;
    } catch (const std::exception& e) { std::cerr << "atlas_probe: " << e.what() << '\n'; return 1; }
}
