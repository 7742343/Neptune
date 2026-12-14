#include "startup_core.hpp"
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>
using namespace neptune::startup_core;
namespace {
std::vector<std::uint8_t> read_file(const char* path) {
    std::ifstream in(path,std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input");
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}
template<class T> void put(std::ostream& out,T value) {
    out.write(reinterpret_cast<const char*>(&value),sizeof(value));
}
template<class T> T get(std::istream& in) {
    T value{}; in.read(reinterpret_cast<char*>(&value),sizeof(value));
    if (!in) throw std::runtime_error("Truncated test frame");
    return value;
}
std::vector<std::uint8_t> get_bytes(std::istream& in,std::size_t size) {
    if (size>0x20000000u) throw std::runtime_error("Test input exceeds original limit");
    std::vector<std::uint8_t> bytes(size);
    in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(size));
    if (!in) throw std::runtime_error("Truncated test data");
    return bytes;
}
}
int main(int argc,char** argv) {
    try {
        if (argc!=4) throw std::runtime_error("Usage: --filters|--fonts|--nlzm|--cache INPUT OUTPUT");
        const std::string mode=argv[1];
        std::ofstream output(argv[3],std::ios::binary);
        if (!output) throw std::runtime_error("Cannot create output");
        if (mode=="--nlzm") {
            const auto input=read_file(argv[2]);
            auto result=unpack_nlzm({input.data(),input.size()});
            output.write(reinterpret_cast<const char*>(result.bytes.data()),static_cast<std::streamsize>(result.bytes.size()));
            std::cout<<"{\"ok\":"<<(result.ok?"true":"false")<<",\"size\":"<<result.bytes.size()
                     <<",\"decoder_result\":"<<result.decoder_result<<",\"decoder_status\":"<<result.decoder_status
                     <<",\"input_consumed\":"<<result.input_consumed<<"}\n";
            return result.ok?0:3;
        }
        if (mode=="--cache") {
            const auto font=read_file(argv[2]);
            auto cache=encode_font_cache({font.data(),font.size()},0x123456789abcdef0ull,0xfedcba9876543210ull);
            ByteView decoded{};
            if (!cached_font_matches({cache.data(),cache.size()},0x123456789abcdef0ull,0xfedcba9876543210ull,decoded) ||
                decoded.size!=font.size() || std::memcmp(decoded.data,font.data(),font.size())!=0)
                throw std::runtime_error("Cache roundtrip mismatch");
            if (cached_font_matches({cache.data(),cache.size()},0,0xfedcba9876543210ull,decoded))
                throw std::runtime_error("Cache stale attribute accepted");
            cache[0]^=1;
            if (cached_font_matches({cache.data(),cache.size()},0x123456789abcdef0ull,0xfedcba9876543210ull,decoded))
                throw std::runtime_error("Cache bad magic accepted");
            cache[0]^=1;
            output.write(reinterpret_cast<const char*>(cache.data()),static_cast<std::streamsize>(cache.size()));
            std::cout<<"{\"status\":\"PASS\",\"cache_checks\":3,\"bytes\":"<<cache.size()<<"}\n";
            return 0;
        }
        std::ifstream input(argv[2],std::ios::binary);
        if (!input) throw std::runtime_error("Cannot open vectors");
        std::size_t count=0;
        while (input.peek()!=std::char_traits<char>::eof()) {
            const auto size=get<std::uint32_t>(input);
            if (mode=="--filters") {
                const auto pc=get<std::uint32_t>(input);
                auto state=get<std::uint32_t>(input);
                auto bytes=get_bytes(input,size);
                const auto done=undo_x86_filter(bytes.data(),bytes.size(),pc,state);
                put(output,static_cast<std::uint64_t>(done)); put(output,state);
                output.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
            } else if (mode=="--fonts") {
                const auto index=get<std::int32_t>(input);
                auto bytes=get_bytes(input,size);
                FontHeader font;
                std::memset(&font,0xa5,sizeof(font));
                font.data=bytes.data(); font.byte_size=size;
                put(output,static_cast<std::int32_t>(initialize_sfnt(font,index)));
                output.write(reinterpret_cast<const char*>(&font)+8,40);
            } else throw std::runtime_error("Unknown test mode");
            ++count;
        }
        if (!output) throw std::runtime_error("Output write failed");
        std::cout<<"{\"status\":\"COMPLETED\",\"cases\":"<<count<<"}\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<"startup_probe: "<<e.what()<<'\n'; return 1; }
}
