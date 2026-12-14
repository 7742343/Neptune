#include "trajectory_slots.hpp"
#include <xmmintrin.h>
namespace T=neptune::business_read_cycle::trajectory;
extern "C" __declspec(dllexport) unsigned trajectory_slots_probe(unsigned mode,
    T::Slots* slots,const T::Request* input,void* image,unsigned csr,unsigned* result){
    const auto old=_mm_getcsr();_mm_setcsr(csr);*result=0;
    if(image){
        auto* base=static_cast<std::uint8_t*>(image);
        auto* original=reinterpret_cast<T::Slots*>(base+0x2d23e0);
        std::memcpy(original,slots,sizeof(*slots));
        if(mode==0)reinterpret_cast<void(*)()>(base+0x74c38)();
        else if(mode==1)*result=reinterpret_cast<bool(*)()>(base+0x74c58)();
        else reinterpret_cast<void(*)(const T::Request*)>(base+0x74dd4)(input);
        std::memcpy(slots,original,sizeof(*slots));
    }else{
        if(mode==0)T::clear(*slots);
        else if(mode==1)*result=T::any(*slots);
        else T::enqueue(*slots,*input);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);return after;
}
