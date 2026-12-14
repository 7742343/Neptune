#include "inactive_peripheral.hpp"

namespace neptune::inactive_peripheral {
void cycle(peripheral_reads::State& reads,peripheral_results::State& results,
           peripheral_reads::Buffers buffers,memory::Scatter& scatter,
           const std::uint32_t& pid,std::int64_t now,const memory::System& system,
           const peripheral_results::Api& api){
    if(!peripheral_reads::prepare(reads,buffers,&scatter,now,system))return;
    // Execute failure does not bypass Clear or consumption. In particular,
    // preserve the original error/retry handling of the actual read counts.
    memory::execute_read(&scatter,0,system);
    memory::clear(&scatter,pid,0x101,system);
    peripheral_results::consume(reads,results,buffers,now,api);
}
}
