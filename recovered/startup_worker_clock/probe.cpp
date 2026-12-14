#include "worker_clock.hpp"
#include <cstdint>
#include <iostream>
#include <string>
struct Inputs { std::uint64_t first, second; unsigned loads; };
std::uint64_t load(void* opaque) {
    auto& s = *static_cast<Inputs*>(opaque);
    return s.loads++ == 0 ? s.first : s.second;
}
int main() {
    std::string id, now_text, first_text, second_text;
    while (std::cin >> id >> now_text >> first_text >> second_text) {
        const auto now = std::stoull(now_text, nullptr, 0);
        Inputs inputs{std::stoull(first_text, nullptr, 0), std::stoull(second_text, nullptr, 0), 0};
        const auto selected = neptune::recovered::select_worker_clock_branch(now, {&inputs, load});
        std::cout << "{\"id\":\"" << id << "\",\"branch\":\"0x"
                  << std::hex << static_cast<std::uint32_t>(selected)
                  << "\",\"loads\":" << std::dec << inputs.loads << "}\n";
    }
}
