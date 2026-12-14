#include "png_decoder.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace neptune::resource_core;
int main(int argc, char** argv) {
    try {
        if (argc != 4) { throw std::runtime_error("Usage: png_probe root list.txt new-output-directory"); }
        const std::filesystem::path root(argv[1]), output(argv[3]);
        if (!std::filesystem::create_directory(output)) { throw std::runtime_error("Output must be new"); }
        std::ifstream list(argv[2]);
        if (!list) { throw std::runtime_error("Input list missing"); }
        std::ofstream metadata(output / "results.tsv");
        ReconstructedPngDecoder decoder;
        std::string name;
        std::size_t ordinal = 0;
        while (std::getline(list, name)) {
            if (!name.empty() && name.back() == '\r') { name.pop_back(); }
            if (name.empty()) { continue; }
            std::ifstream input(root / name, std::ios::binary);
            if (!input) { throw std::runtime_error("PNG input missing: " + name); }
            const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)), {});
            DecodedRgba image;
            const auto ok = decoder.decode_rgba8({bytes.data(), bytes.size()}, image);
            metadata << ordinal << '\t' << name << '\t' << (ok ? 1 : 0) << '\t'
                     << image.width << '\t' << image.height << '\t' << image.pixels.size() << '\t' << decoder.last_error() << '\n';
            if (ok) {
                std::ofstream pixels(output / (std::to_string(ordinal) + ".rgba"), std::ios::binary);
                pixels.write(reinterpret_cast<const char*>(image.pixels.data()), static_cast<std::streamsize>(image.pixels.size()));
                if (!pixels) { throw std::runtime_error("RGBA write failed"); }
            } else if (image.width || image.height || !image.pixels.empty()) {
                throw std::runtime_error("Decode failure returned partial image");
            }
            ++ordinal;
        }
        if (!metadata) { throw std::runtime_error("Metadata write failed"); }
        std::cout << "{\"decoded_cases\":" << ordinal << ",\"output\":\"results.tsv\"}\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << "png_probe: " << e.what() << '\n'; return 1; }
}
