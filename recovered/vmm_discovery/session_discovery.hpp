#pragma once
#include "keyboard_discovery.hpp"
namespace neptune::vmm_discovery {
// E6158. output, session_id and cache_enabled are views of 5EB348, 5EB340,
// and 5EB11F; no additional persistent owner is introduced.
bool discover_user_session(std::uint64_t& output,std::uint32_t session_id,
    bool cache_enabled,const KeyboardEnvironment&);
}
