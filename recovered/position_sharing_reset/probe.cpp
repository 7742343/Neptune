#include "position_sharing_reset.hpp"
#include <cstring>
extern "C" __declspec(dllexport) std::uint32_t reset_probe(void* bytes) {
    neptune::position_sharing::State state;
    std::memcpy(&state,bytes,sizeof(state));
    const auto result=neptune::position_sharing::reset_for_missing_actor(state);
    std::memcpy(bytes,&state,sizeof(state));
    return static_cast<std::uint32_t>(result);
}
