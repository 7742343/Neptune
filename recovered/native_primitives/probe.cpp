// Text-protocol runner for the reconstructed source only. No target loading,
// executable-memory allocation, process access, networking, or emulation.
#include "primitives.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::uint64_t parse_hex(const std::string& text) {
    if (text.empty() || text[0] == '-') {
        throw std::invalid_argument("nonnegative hexadecimal integer required");
    }
    std::size_t used = 0;
    const auto value = std::stoull(text, &used, 16);
    if (used != text.size()) {
        throw std::invalid_argument("invalid hexadecimal integer");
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
        result.push_back(static_cast<std::uint8_t>(parse_hex(text.substr(index, 2))));
    }
    return result;
}

std::string hex_bytes(const std::vector<std::uint8_t>& bytes) {
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    for (const auto byte : bytes) {
        out << std::setw(2) << static_cast<unsigned int>(byte);
    }
    return out.str();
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
    if (fields[0] == "mix32" && fields.size() == 4U) {
        auto out = parse_bytes(fields[3]);
        if (out.size() != 8U) {
            throw std::invalid_argument("mix32 requires exactly 8 initial output bytes");
        }
        const auto* returned = mix_valid32_inferred(parse_hex(fields[1]), out.data(),
                                                    parse_hex(fields[2]));
        std::cout << "mix32 " << hex_bytes(out) << ' ' << (returned == out.data() ? 1 : 0) << '\n';
    } else if (fields[0] == "hash131" && fields.size() == 2U) {
        const auto bytes = parse_bytes(fields[1]);
        const auto result = hash131_signed_bytes_inferred(bytes.data(), bytes.size());
        std::cout << "hash131 " << std::hex << std::setfill('0') << std::setw(8)
                  << result << '\n';
    } else if (fields[0] == "gf256" && fields.size() == 3U) {
        const auto a = parse_hex(fields[1]);
        const auto b = parse_hex(fields[2]);
        if (a > 0xFFU || b > 0xFFU) {
            throw std::invalid_argument("gf256 operands must fit one byte");
        }
        const auto result = gf256_multiply_inferred(static_cast<std::uint8_t>(a),
                                                    static_cast<std::uint8_t>(b));
        std::cout << "gf256 " << std::hex << std::setfill('0') << std::setw(2)
                  << static_cast<unsigned int>(result) << '\n';
    } else {
        throw std::invalid_argument("expected mix32 VALUE SEED OUT8HEX, hash131 HEX_OR_DASH, or gf256 A B");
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
