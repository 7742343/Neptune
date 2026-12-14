#include "resource_core.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <utility>

using namespace neptune::resource_core;

namespace {
// These fixtures are not production rendering/decoder implementations.
struct ThrowingPolicy final : FailurePolicy {
    void fail(const Failure& value) override { throw FailureException(value); }
};

struct RecordingAtlasFixture final : AtlasBackend {
    AtlasPosition result{10, 20};
    std::uint16_t reserve_width = 0, reserve_height = 0;
    std::size_t reserves = 0, uploads = 0;
    RgbaUpload last{};
    bool fail_reserve = false, fail_upload = false, copy_pixels = false;
    std::vector<std::uint8_t> copied_pixels;
    AtlasPosition reserve(std::uint16_t width, std::uint16_t height) override {
        ++reserves;
        reserve_width = width;
        reserve_height = height;
        if (fail_reserve) { throw std::runtime_error("reserve fixture interruption"); }
        return result;
    }
    void upload(const RgbaUpload& value) override {
        ++uploads;
        last = value;
        if (fail_upload) { throw std::runtime_error("upload fixture interruption"); }
        if (copy_pixels) {
            const auto size = static_cast<std::size_t>(value.row_pitch) * value.height;
            copied_pixels.assign(value.rgba, value.rgba + size);
        }
    }
};

struct DecoderFixture final : PngDecoder {
    bool succeeds = true;
    std::size_t calls = 0;
    bool decode_rgba8(ByteView bytes, DecodedRgba& out) override {
        ++calls;
        if (!succeeds || bytes.size != 2 || bytes.data[0] != 0x12 || bytes.data[1] != 0x34) { return false; }
        out = {2, 1, {1, 2, 3, 59, 4, 5, 6, 60}};
        return true;
    }
};

struct Checks {
    std::size_t count = 0;
    void check(bool value, const char* message) {
        ++count;
        if (!value) { throw std::runtime_error(message); }
    }
    template<class F> void fails(F&& action, FailureKind expected, const char* message) {
        try { action(); }
        catch (const FailureException& error) { check(error.detail.kind == expected, message); return; }
        check(false, message);
    }
};

std::uint32_t bits(float value) {
    std::uint32_t result = 0;
    static_assert(sizeof(result) == sizeof(value));
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

void put_u32(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) { bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (i * 8)); }
}

struct MemberFixture { std::string name; std::vector<std::uint8_t> payload; };
std::vector<std::uint8_t> make_archive(const std::vector<MemberFixture>& members) {
    std::size_t index_end = 8, total = 0;
    for (const auto& item : members) { index_end += 4 + item.name.size() + 1 + 8; total += item.payload.size(); }
    std::vector<std::uint8_t> bytes(index_end + total, 0);
    put_u32(bytes, 0, 0x4e654173u);
    put_u32(bytes, 4, static_cast<std::uint32_t>(index_end));
    std::size_t cursor = 8, payload_at = index_end;
    for (const auto& item : members) {
        put_u32(bytes, cursor, 0x3e3e3e3eu);
        cursor += 4;
        std::copy(item.name.begin(), item.name.end(), bytes.begin() + static_cast<std::ptrdiff_t>(cursor));
        cursor += item.name.size() + 1;
        put_u32(bytes, cursor, static_cast<std::uint32_t>(payload_at));
        put_u32(bytes, cursor + 4, static_cast<std::uint32_t>(item.payload.size()));
        cursor += 8;
        std::copy(item.payload.begin(), item.payload.end(), bytes.begin() + static_cast<std::ptrdiff_t>(payload_at));
        payload_at += item.payload.size();
    }
    return bytes;
}

ByteView view(const std::vector<std::uint8_t>& data) { return {data.data(), data.size()}; }

std::vector<std::uint8_t> read_file(const char* path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) { throw std::runtime_error("Cannot open probe input"); }
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

int selftest() {
    Checks t;
    ThrowingPolicy policy;
    TextureIndex index(policy);
    RecordingAtlasFixture atlas;
    static const std::uint8_t sentinel = 0;
    auto raw = index.raw_bytes();
    t.check(raw.size == 0x7000 && std::all_of(raw.data, raw.data + raw.size, [](auto x) { return x == 0; }), "initial zero layout");
    t.check(index.lookup(0) == nullptr, "empty slot must precede hash==0");
    const auto& first = index.insert(0, 4, 32, &sentinel, atlas);
    t.check(index.lookup(0) == &first && first.width == 4 && first.height == 2, "basic insert/find/dimensions");
    t.check(atlas.reserve_width == 5 && atlas.reserve_height == 3 && atlas.last.row_pitch == 16, "reserve/upload arguments");
    t.check(bits(first.u0) == bits(10.0f / 2048.0f) && bits(first.v0) == bits(20.0f / 2048.0f) &&
            bits(first.u1) == bits(14.0f / 2048.0f) && bits(first.v1) == bits(22.0f / 2048.0f), "exact float UV bits");
    t.check(first.reserved_05 == 0 && first.reserved_0a == 0, "unknown bytes preserved");
    const auto before = index.slots();
    const auto reserve_count = atlas.reserves;
    t.fails([&] { index.insert(0, 0, 0, &sentinel, atlas); }, FailureKind::duplicate_hash, "duplicate before width division");
    t.check(std::memcmp(before.data(), index.slots().data(), 0x7000) == 0 && atlas.reserves == reserve_count,
            "duplicate must neither overwrite nor reach backend");

    index.clear();
    index.insert(0xffffffffu, 3, 25, &sentinel, atlas);
    index.insert(0x3ffu, 1, 4, &sentinel, atlas);
    t.check(index.lookup(0xffffffffu) == &index.slots()[1023] && index.lookup(0x3ffu) == &index.slots()[0],
            "collision wraps last bucket to zero");
    t.check(index.slots()[1023].height == 2, "pixel byte quotient floors without divisibility guard");
    t.check(index.lookup(0x7ffu) == nullptr, "collided missing key reaches first empty slot");
    index.clear();
    index.insert(1, 1, 4u * (65536u + 2u), &sentinel, atlas);
    t.check(index.slots()[1].height == 2 && atlas.reserve_height == 3, "height and reserve low16 semantics");
    index.clear();
    index.insert(2, 65535, 0, &sentinel, atlas);
    t.check(atlas.reserve_width == 0 && atlas.reserve_height == 1 && index.slots()[2].height == 0,
            "reserve width lower16 wrap; zero height allowed in raw contract");
    index.clear();
    t.fails([&] { index.insert(4, 0, 4, &sentinel, atlas); }, FailureKind::zero_width, "zero width rejected before commit");
    t.check(index.lookup(4) == nullptr, "zero width leaves no occupied slot");

    for (std::uint32_t i = 0; i < 1024; ++i) { index.insert(i, 1, 4, &sentinel, atlas); }
    t.check(index.lookup(1023) == &index.slots()[1023], "full table can still find existing key");
    t.fails([&] { static_cast<void>(index.lookup(1024)); }, FailureKind::table_full, "full-table missing lookup is fatal");
    t.fails([&] { index.insert(1024, 0, 0, &sentinel, atlas); }, FailureKind::table_full, "full table precedes width division");
    t.fails([&] { index.insert(1023, 1, 4, &sentinel, atlas); }, FailureKind::duplicate_hash, "full-table duplicate is duplicate");

    index.clear();
    atlas.fail_reserve = true;
    bool reserve_interrupted = false;
    try { index.insert(10, 2, 16, &sentinel, atlas); }
    catch (const std::runtime_error&) { reserve_interrupted = true; }
    t.check(reserve_interrupted, "reserve fixture should interrupt");
    t.check(index.slots()[10].occupied == 1 && index.slots()[10].width == 2 &&
            bits(index.slots()[10].u0) == 0, "commit before reserve; no rollback");
    atlas.fail_reserve = false;
    index.clear();
    atlas.fail_upload = true;
    bool upload_interrupted = false;
    try { index.insert(11, 2, 16, &sentinel, atlas); }
    catch (const std::runtime_error&) { upload_interrupted = true; }
    t.check(upload_interrupted, "upload fixture should interrupt");
    t.check(index.slots()[11].occupied == 1 && bits(index.slots()[11].u1) == 0,
            "UV stored after upload");
    atlas.fail_upload = false;

    DecodedRgba pixels{4, 1, {1, 2, 3, 0, 4, 5, 6, 59, 7, 8, 9, 60, 10, 11, 12, 255}};
    apply_original_alpha_threshold(pixels, policy);
    t.check(pixels.pixels == std::vector<std::uint8_t>({0, 0, 0, 0, 0, 0, 0, 0, 7, 8, 9, 60, 10, 11, 12, 255}),
            "alpha threshold strict less-than and clears all channels");
    DecodedRgba malformed{2, 1, {1}};
    t.fails([&] { apply_original_alpha_threshold(malformed, policy); }, FailureKind::decoded_image_shape,
            "decoder shape integration guard");

    const auto input = make_archive({{"a.png", {0x12, 0x34}}, {"B.PNG", {7}}, {"aux.txt", {8, 9}}});
    const auto archive = AssertsArchive::parse(view(input), policy);
    t.check(archive.entries().size() == 3 && archive.entries()[0].index_offset == 8, "archive record start and count");
    t.check(archive.entries()[0].payload_offset == archive.index_end(), "payload offset is file-relative");
    t.check(archive.entries()[0].is_png && !archive.entries()[1].is_png && !archive.entries()[2].is_png,
            "PNG extension case-sensitive and non-PNG retained");
    t.check(archive.payload(archive.entries()[0]).size == 2 && archive.payload(archive.entries()[0]).data[1] == 0x34,
            "payload view boundaries");
    index.clear();
    DecoderFixture decoder;
    atlas.copy_pixels = true;
    const auto loaded = load_png_entries(archive, index, decoder, atlas, policy);
    t.check(loaded.png_registered == 1 && loaded.non_png_not_handled == 2 && decoder.calls == 1,
            "PNG pipeline does not claim non-PNG branch handled");
    t.check(atlas.copied_pixels == std::vector<std::uint8_t>({0, 0, 0, 0, 4, 5, 6, 60}),
            "actual decoded fixture bytes thresholded before backend");
    decoder.succeeds = false;
    t.fails([&] { load_png_entries(archive, index, decoder, atlas, policy); }, FailureKind::png_decode,
            "decoder failure before index registration");

    auto bad = input;
    auto parse_bad = [&](FailureKind expected, const char* message) {
        t.fails([&] { AssertsArchive::parse(view(bad), policy); }, expected, message);
    };
    bad.assign(11, 0); parse_bad(FailureKind::archive_too_short, "archive min12");
    bad = input; bad[0] = 0; parse_bad(FailureKind::archive_magic, "archive magic");
    bad = input; put_u32(bad, 4, 11); parse_bad(FailureKind::archive_index_too_small, "index min12");
    bad = input; put_u32(bad, 4, static_cast<std::uint32_t>(bad.size() + 1));
    parse_bad(FailureKind::archive_index_outside_file, "bounded index");
    bad = input; bad[8] = 0; parse_bad(FailureKind::archive_marker, "entry marker");
    bad = input; put_u32(bad, 4, archive.entries()[1].index_offset + 2);
    parse_bad(FailureKind::archive_marker_truncated, "marker truncation");
    bad = input; std::fill(bad.begin() + 12, bad.begin() + archive.index_end(), std::uint8_t{0x41});
    parse_bad(FailureKind::archive_name_unterminated, "bounded name terminator");
    constexpr std::size_t offset_field = 8 + 4 + 5 + 1;
    bad = input; put_u32(bad, 4, static_cast<std::uint32_t>(offset_field + 2));
    parse_bad(FailureKind::archive_offset_truncated, "offset field truncation");
    bad = input; put_u32(bad, 4, static_cast<std::uint32_t>(offset_field + 6));
    parse_bad(FailureKind::archive_size_truncated, "length field truncation");
    bad = input; put_u32(bad, offset_field, static_cast<std::uint32_t>(bad.size() + 1));
    parse_bad(FailureKind::archive_payload_offset, "payload offset bounds");
    bad = input; put_u32(bad, offset_field + 4, static_cast<std::uint32_t>(bad.size()));
    parse_bad(FailureKind::archive_payload_range, "payload length bounds");
    std::cout << "{\"status\":\"PASS\",\"checks\":" << t.count
              << ",\"scope\":\"reconstructed pure logic and explicit fixtures; not GPU or target runtime acceptance\"}\n";
    return 0;
}

std::uint64_t number(std::istringstream& stream, std::uint64_t maximum) {
    std::string token;
    if (!(stream >> token) || token.empty() || token[0] == '-') { throw std::runtime_error("Missing/negative vector number"); }
    std::size_t used = 0;
    const auto value = std::stoull(token, &used, 0);
    if (used != token.size() || value > maximum) { throw std::runtime_error("Vector number outside declared type"); }
    return value;
}

int vectors(const char* input_path, const char* trace_path, const char* table_path) {
    std::ifstream input(input_path);
    std::ofstream trace(trace_path, std::ios::binary);
    if (!input || !trace) { throw std::runtime_error("Cannot open vector/trace file"); }
    ThrowingPolicy policy;
    TextureIndex index(policy);
    RecordingAtlasFixture atlas;
    static const std::uint8_t fixture_pointer = 0; // No backend dereference in vector mode.
    std::string line;
    std::size_t ordinal = 0;
    while (std::getline(input, line)) {
        if (line.empty() || line[0] == '#') { continue; }
        std::istringstream row(line);
        char operation = 0;
        row >> operation;
        const TextureSlot* result = nullptr;
        std::uint32_t hash = 0;
        Failure failure{static_cast<FailureKind>(0), 0, 0, 0};
        const auto reserve_before = atlas.reserves, upload_before = atlas.uploads;
        try {
            if (operation == 'Z') { index.clear(); }
            else if (operation == 'L') {
                hash = static_cast<std::uint32_t>(number(row, 0xffffffffu));
                result = index.lookup(hash);
            } else if (operation == 'I') {
                hash = static_cast<std::uint32_t>(number(row, 0xffffffffu));
                const auto width = static_cast<std::uint16_t>(number(row, 0xffffu));
                const auto size = static_cast<std::uint32_t>(number(row, 0xffffffffu));
                atlas.result.x = static_cast<std::uint16_t>(number(row, 0xffffu));
                atlas.result.y = static_cast<std::uint16_t>(number(row, 0xffffu));
                result = &index.insert(hash, width, size, &fixture_pointer, atlas);
            } else { throw std::runtime_error("Unknown vector operation"); }
        } catch (const FailureException& error) { failure = error.detail; }
        const auto slot = result ? static_cast<int>(result - index.slots().data()) : -1;
        trace << "{\"step\":" << ordinal++ << ",\"op\":\"" << operation << "\",\"hash\":" << hash
              << ",\"slot\":" << slot << ",\"failure\":" << static_cast<int>(failure.kind)
              << ",\"rva\":" << failure.original_rva << ",\"fastfail\":" << failure.fastfail_code
              << ",\"reserve_calls\":" << atlas.reserves - reserve_before
              << ",\"upload_calls\":" << atlas.uploads - upload_before;
        if (atlas.reserves != reserve_before) {
            trace << ",\"reserve\":[" << atlas.reserve_width << ',' << atlas.reserve_height << ']';
        }
        if (atlas.uploads != upload_before) {
            trace << ",\"upload\":[" << atlas.last.position.x << ',' << atlas.last.position.y << ','
                  << atlas.last.width << ',' << atlas.last.height << ',' << atlas.last.row_pitch << ']';
        }
        if (result) {
            trace << ",\"uv_bits\":[" << bits(result->u0) << ',' << bits(result->v0) << ','
                  << bits(result->u1) << ',' << bits(result->v1) << ']';
        }
        trace << "}\n";
    }
    std::ofstream table(table_path, std::ios::binary);
    if (!table) { throw std::runtime_error("Cannot open final table dump"); }
    const auto bytes = index.raw_bytes();
    table.write(reinterpret_cast<const char*>(bytes.data), static_cast<std::streamsize>(bytes.size));
    if (!trace || !table) { throw std::runtime_error("Probe output write failed"); }
    std::cout << "{\"status\":\"VECTORS_COMPLETED\",\"steps\":" << ordinal << ",\"table_bytes\":28672}\n";
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--selftest") { return selftest(); }
        if (argc == 7 && std::string(argv[1]) == "--vectors" && std::string(argv[3]) == "--trace" &&
            std::string(argv[5]) == "--table") { return vectors(argv[2], argv[4], argv[6]); }
        if (argc == 6 && std::string(argv[1]) == "--alpha") {
            std::istringstream shape(std::string(argv[3]) + " " + argv[4]);
            DecodedRgba image;
            image.width = static_cast<std::uint32_t>(number(shape, 0xffffffffu));
            image.height = static_cast<std::uint32_t>(number(shape, 0xffffffffu));
            image.pixels = read_file(argv[2]);
            ThrowingPolicy policy;
            apply_original_alpha_threshold(image, policy);
            std::ofstream output(argv[5], std::ios::binary);
            output.write(reinterpret_cast<const char*>(image.pixels.data()),
                         static_cast<std::streamsize>(image.pixels.size()));
            if (!output) { throw std::runtime_error("Alpha probe output write failed"); }
            std::cout << "{\"status\":\"ALPHA_COMPLETED\",\"bytes\":" << image.pixels.size() << "}\n";
            return 0;
        }
        if (argc == 3 && std::string(argv[1]) == "--inspect-archive") {
            const auto bytes = read_file(argv[2]);
            ThrowingPolicy policy;
            const auto archive = AssertsArchive::parse(view(bytes), policy);
            const auto png = std::count_if(archive.entries().begin(), archive.entries().end(), [](const auto& e) { return e.is_png; });
            std::cout << "{\"status\":\"PARSED\",\"entries\":" << archive.entries().size()
                      << ",\"png\":" << png << ",\"non_png\":" << archive.entries().size() - static_cast<std::size_t>(png)
                      << ",\"index_end\":" << archive.index_end() << "}\n";
            return 0;
        }
        std::cerr << "Usage: --selftest | --inspect-archive FILE | --vectors FILE --trace JSONL --table BIN | --alpha INPUT WIDTH HEIGHT OUTPUT\n";
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "resource_probe: " << error.what() << '\n';
        return 1;
    }
}
