#include "status_text.hpp"
#include <array>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace neptune::status_text;
struct Model {
    Inputs* inputs;
    State* state;
    Inputs after_enter;
    int enters = 0, leaves = 0;
    std::uint64_t entered_length = 0, left_length = 0;
};
static void enter(void* ptr) {
    auto& m = *static_cast<Model*>(ptr);
    ++m.enters; m.entered_length = m.state->first_line_bytes;
    *m.inputs = m.after_enter;
}
static void leave(void* ptr) {
    auto& m = *static_cast<Model*>(ptr);
    ++m.leaves; m.left_length = m.state->first_line_bytes;
}
static std::vector<CodeUnit> decode(const std::string& hex) {
    std::vector<CodeUnit> v;
    if (hex != "-") {
        for (std::size_t i = 0; i < hex.size(); i += 4) {
            const auto lo = std::stoul(hex.substr(i,2),nullptr,16);
            const auto hi = std::stoul(hex.substr(i+2,2),nullptr,16);
            v.push_back(static_cast<CodeUnit>(lo | (hi << 8)));
        }
    }
    v.resize(v.size()+512,0);
    return v;
}
int main() {
    std::string id, mode, hex;
    std::uint64_t length;
    std::uint32_t tag;
    int lang, null_index, pattern;
    while (std::cin >> id >> mode >> length >> lang >> tag >> null_index >> pattern >> hex) {
        auto text = decode(hex);
        const CodeUnit alt0[] = {0x4E2D, 13, 10, 0x6587, 0};
        const CodeUnit alt2[] = {0xD83D, 0xDE80, 10, 0xD800, 0};
        const CodeUnit* table[3] = {alt0, text.data(), alt2};
        if (null_index >= 0) table[null_index] = nullptr;
        State s{};
        std::memset(s.buffer.data(),pattern,sizeof(s.buffer));
        s.selected_table = reinterpret_cast<const CodeUnit* const*>(UINT64_C(0x1122334455667788));
        s.source_tag=0x89ABCDEF; s.first_line_bytes=UINT64_C(0x123456789ABCDEF0); s.update_pending=0xA5;
        Inputs input{(lang+1)%3,0xDEADBEEF};
        Model m{&input,&s,{lang,tag}};
        if (mode=="direct") assign(s,text.data(),length);
        else publish(s,table,input,Lock{&m,enter,leave});
        std::ostringstream bytes;
        bytes << std::hex << std::setfill('0');
        for(auto ch:s.buffer)bytes << std::setw(2) << (ch&255) << std::setw(2) << (ch>>8);
        std::cout << "{\"id\":\"" << id << "\",\"buffer\":\"" << bytes.str()
            << "\",\"table_changed\":" << (s.selected_table==table ? "true":"false")
            << ",\"source_tag\":" << s.source_tag << ",\"first_line_bytes\":\"" << std::hex << s.first_line_bytes
            << "\",\"pending\":" << std::dec << static_cast<unsigned>(s.update_pending)
            << ",\"enters\":" << m.enters << ",\"leaves\":" << m.leaves
            << ",\"entered_length\":\"" << std::hex << m.entered_length << "\",\"left_length\":\"" << m.left_length
            << "\"}" << std::dec << '\n';
    }
}
