#pragma once
#include "../peripheral_results/peripheral_results.hpp"

namespace neptune::inactive_peripheral {
// E95E0. The inactive render path uses its own 5EAFB8 scatter owner; it is
// not the active business frame's 287688 batch. pid is the live 5EB124 field.
// Output buffers must be the same samples/temporary owners consumed by UI.
void cycle(peripheral_reads::State&,peripheral_results::State&,
           peripheral_reads::Buffers,memory::Scatter&,const std::uint32_t& pid,
           std::int64_t now,const memory::System&,const peripheral_results::Api&);
}
