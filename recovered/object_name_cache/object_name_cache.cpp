#include "object_name_cache.hpp"
#include <cstring>
namespace neptune::object_names {
void reset(Cache& cache,Variant variant,const font::RasterMemory& memory){
    if(!cache.buckets){
        cache.buckets=static_cast<Entry*>(memory.allocate(memory.user,0xc000));
        std::memset(cache.buckets,0,0xc000);
        cache.sentinel.kind=variant==Variant::mode1?1:0;
        cache.sentinel.name=u"NullObject";
        if(variant==Variant::mode1)cache.sentinel.secondary_name=u"NullObject";
    }else{
        for(unsigned i=0;i<0x400;++i){
            auto& bucket=cache.buckets[i];
            if(!bucket.valid)continue;
            bucket.valid=0;
            for(auto* item=bucket.next;item;item=item->next)item->valid=0;
        }
    }
    cache.first=&cache.sentinel;
    cache.last=&cache.sentinel;
}
}
