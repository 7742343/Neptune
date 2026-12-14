#pragma once
#include "initialization.hpp"
namespace neptune::vmm_discovery {
// Bind actual original export slots after load_original has succeeded.
// Caller retains real allocation/diagnostic/registry interfaces; none are
// replaced by defaults here. Handle/PID are refreshed by InitializationView.
bool bind_original_runtime(InitializationEnvironment&,std::uint32_t optimization);
}
