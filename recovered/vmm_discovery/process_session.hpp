#pragma once
#include "shared_data.hpp"
namespace neptune::vmm_discovery {
// E7070 and E73D8, including their deliberately different byte-count rules.
std::uint32_t read_session_flags(std::uint64_t,const KernelOffsets&,const Memory&);
std::uint32_t read_session_id(std::uint64_t,const KernelOffsets&,const Memory&);
}
