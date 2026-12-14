#include "trajectory_slots.hpp"
#include <xmmintrin.h>
namespace neptune::business_read_cycle::trajectory {
void clear(Slots& slots) noexcept {
    for(auto& slot:slots.entries){slot.initialized=0;slot.active=0;}
}
bool any(const Slots& slots) noexcept {
    for(const auto& slot:slots.entries)if(slot.active)return true;
    return false;
}
void enqueue(Slots& slots,const Request& request) noexcept {
    std::size_t index=0;
    while(index<slots.entries.size()&&slots.entries[index].active)++index;
    if(index==slots.entries.size()){
        index=0;
        for(std::size_t i=1;i<slots.entries.size();++i){
            float previous,candidate;
            std::memcpy(&previous,slots.entries[index].request.bytes.data()+0x50,4);
            std::memcpy(&candidate,slots.entries[i].request.bytes.data()+0x50,4);
            // COMISS/CMOVA: ties and unordered comparisons retain the earlier
            // slot, while NaNs still set the original MXCSR invalid flag.
            if(_mm_comigt_ss(_mm_set_ss(previous),_mm_set_ss(candidate)))index=i;
        }
    }
    auto& slot=slots.entries[index];
    slot.request=request;
    slot.computed.fill(0);
    slot.initialized=0;slot.active=1;
}
}
