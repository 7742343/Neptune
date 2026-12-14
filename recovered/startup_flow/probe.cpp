// Text-protocol runner for the reconstructed source only. Run in the assigned
// VM, not the host. No original EXE loading, executable-memory allocation,
// process access, registry access, networking, or emulation is performed here.
#include "startup_flow.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::uint64_t parse_hex(const std::string& text,
                        std::uint64_t maximum = UINT64_MAX) {
    if (text.empty() || text[0] == '-') {
        throw std::invalid_argument("nonnegative hexadecimal integer required");
    }
    std::size_t used = 0;
    const auto value = std::stoull(text, &used, 16);
    if (used != text.size() || value > maximum) {
        throw std::invalid_argument("invalid or out-of-range hexadecimal integer");
    }
    return value;
}

std::vector<std::uint8_t> parse_bytes(const std::string& text) {
    if (text == "-") {
        return {};
    }
    if ((text.size() & 1U) != 0U) {
        throw std::invalid_argument("hex byte string must have even length");
    }
    std::vector<std::uint8_t> result;
    result.reserve(text.size() / 2U);
    for (std::size_t index = 0; index < text.size(); index += 2U) {
        result.push_back(static_cast<std::uint8_t>(parse_hex(text.substr(index, 2), 255U)));
    }
    return result;
}

template <std::size_t N>
std::array<std::uint8_t, N> parse_fixed(const std::string& text) {
    const auto bytes = parse_bytes(text);
    if (bytes.size() != N) {
        throw std::invalid_argument("fixed byte array has the wrong size");
    }
    std::array<std::uint8_t, N> result{};
    std::copy(bytes.begin(), bytes.end(), result.begin());
    return result;
}

std::vector<std::uint16_t> parse_name(const std::string& text) {
    const auto bytes = parse_bytes(text);
    if ((bytes.size() & 1U) != 0U) {
        throw std::invalid_argument("UTF-16LE name requires an even byte count");
    }
    std::vector<std::uint16_t> units;
    units.reserve(bytes.size() / 2U + 1U);
    for (std::size_t index = 0; index < bytes.size(); index += 2U) {
        units.push_back(static_cast<std::uint16_t>(
            static_cast<unsigned int>(bytes[index])
            | (static_cast<unsigned int>(bytes[index + 1U]) << 8U)));
    }
    units.push_back(0);  // Input grammar supplies storage; original uses wcslen.
    return units;
}

template <std::size_t N>
std::string hex_bytes(const std::array<std::uint8_t, N>& bytes) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const auto byte : bytes) {
        out << std::setw(2) << static_cast<unsigned int>(byte);
    }
    return out.str();
}

std::uint32_t u32(const std::string& text) {
    return static_cast<std::uint32_t>(parse_hex(text, UINT32_MAX));
}

void process_line(const std::string& line) {
    using namespace neptune::recovered;
    std::istringstream input(line);
    std::vector<std::string> fields;
    std::string field;
    while (input >> field) {
        fields.push_back(field);
    }
    if (fields.empty() || fields[0][0] == '#') {
        return;
    }
    if (fields[0] == "clamp" && fields.size() == 3U) {
        const auto result = clamp_index_bits_inferred(
            static_cast<std::uint16_t>(parse_hex(fields[1], UINT16_MAX)),
            static_cast<std::uint16_t>(parse_hex(fields[2], UINT16_MAX)));
        std::cout << "clamp " << std::hex << std::setfill('0') << std::setw(4)
                  << result << '\n';
    } else if (fields[0] == "radar" && fields.size() == 3U) {
        const auto old_data = parse_fixed<23>(fields[1]);
        auto out = parse_fixed<38>(fields[2]);
        migrate_radar_v1_to_v2_before_store_inferred(old_data, out);
        const auto before_store = out;
        terminate_radar_v2_strings_inferred(out);
        std::cout << "radar " << hex_bytes(before_store) << ' '
                  << hex_bytes(out) << '\n';
    } else if (fields[0] == "record" && fields.size() == 4U) {
        const auto record = encode_process_record_inferred(
            u32(fields[1]), u32(fields[2]), parse_hex(fields[3]));
        std::cout << "record " << hex_bytes(record) << '\n';
    } else if (fields[0] == "token" && fields.size() == 3U) {
        const bool result = process_token_matches_inferred(
            parse_hex(fields[1]), parse_hex(fields[2]));
        std::cout << "token " << (result ? 1 : 0) << '\n';
    } else if (fields[0] == "entry" && fields.size() == 5U) {
        const auto name = parse_name(fields[4]);
        const bool result = process_entry_matches_inferred(
            u32(fields[1]), u32(fields[2]), u32(fields[3]), name.data());
        std::cout << "entry " << (result ? 1 : 0) << '\n';
    } else if (fields[0] == "match" && fields.size() == 5U) {
        const auto name = parse_name(fields[4]);
        const bool result = process_record_matches_entry_inferred(
            parse_fixed<16>(fields[1]), parse_hex(fields[2]), u32(fields[3]), name.data());
        std::cout << "match " << (result ? 1 : 0) << '\n';
    } else {
        throw std::invalid_argument(
            "expected clamp INDEX COUNT | radar OLD23HEX OUT38HEX | "
            "record PID HASH TOKEN | token RECORDED CURRENT | "
            "entry PID HASH OBSERVED_PID UTF16LEHEX_OR_DASH | "
            "match RECORD16HEX CURRENT OBSERVED_PID UTF16LEHEX_OR_DASH");
    }
}

}  // namespace

int main() {
    try {
        std::string line;
        while (std::getline(std::cin, line)) {
            process_line(line);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "error: " << error.what() << '\n';
        return 2;
    }
}
