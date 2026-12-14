#include "memory_batch.hpp"
namespace neptune::memory {
namespace {
const Operations& selected(const Scatter& s,const System& api){return api.operations[s.kind!=0];}
std::int32_t request(Batch& b,std::uint64_t address,std::uint32_t size,void* output,const System& api){
    ++b.count;return prepare_read(&b.scatter,address,size,output,nullptr,api);
}
}
std::int32_t clear(Scatter* s,std::uint32_t pid,std::uint32_t flags,const System& api){
    if(s&&s->handle){const auto fn=selected(*s,api).clear;if(fn)return fn(s->handle,pid,flags);}return 0;
}
void close(Scatter* s,const System& api){
    if(s&&s->handle){const auto fn=selected(*s,api).close;if(fn)fn(s->handle);s->handle=0;s->kind=0;s->requested_kind=0;}
}
void update_mode(Scatter* s,const System& api){
    if(!s||!s->handle)return;
    const auto desired=std::uint32_t(api.current_optimization()!=0);
    if(desired==s->requested_kind)return;
    if(desired!=s->kind&&api.convert){
        Handle replacement=0;
        if(api.convert(s->handle,&replacement,desired)&&replacement){
            const auto fn=selected(*s,api).close;if(fn)fn(s->handle);
            s->handle=replacement;s->kind=desired;
        }
    }
    // A failed conversion still records this requested mode. Retrying it on
    // every frame would differ from the original and can churn real handles.
    s->requested_kind=desired;
}
std::int32_t execute(Scatter* s,const System& api){
    if(!s||!s->handle)return 0;
    update_mode(s,api);const auto fn=selected(*s,api).execute;
    return fn?fn(s->handle):0;
}
std::int32_t execute_read(Scatter* s,std::uint32_t flags,const System& api){
    if(!s||!s->handle)return 0;
    update_mode(s,api);const auto fn=selected(*s,api).execute_read;
    return fn?fn(s->handle,flags):0;
}
bool initialize(Scatter* s,Handle vmm,std::uint32_t pid,std::uint32_t flags,const System& api){
    if(!s)return false;
    s->handle=0;s->kind=0;s->requested_kind=0;
    if(api.current_optimization()&&api.operations[1].initialize){
        s->handle=api.operations[1].initialize(vmm,pid,flags);s->kind=s->handle!=0;
    }
    if(!s->handle){
        const auto fn=api.operations[0].initialize;s->handle=fn?fn(vmm,pid,flags):0;s->kind=0;
    }
    s->requested_kind=api.current_optimization()!=0;return s->handle!=0;
}
std::int32_t prepare_read(Scatter* s,std::uint64_t address,std::uint32_t size,void* output,std::uint32_t* read,const System& api){
    if(s&&s->handle){const auto fn=selected(*s,api).prepare_read;if(fn)return fn(s->handle,address,size,output,read);}return 0;
}
std::int32_t prepare_write(Scatter* s,std::uint64_t address,const void* input,std::uint32_t size,const System& api){
    if(s&&s->handle){const auto fn=selected(*s,api).prepare_write;if(fn)return fn(s->handle,address,input,size);}return 0;
}
std::int32_t read_u8(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,1,o,s);}
std::int32_t read_u32(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,4,o,s);}
std::int32_t read_48(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,0x30,o,s);}
std::int32_t read_106(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,0x6a,o,s);}
std::int32_t read_12(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,0xc,o,s);}
std::int32_t read_56(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,0x38,o,s);}
std::int32_t read_u64(Batch& b,std::uint64_t a,void* o,const System& s){return request(b,a,8,o,s);}
std::int32_t read_u64_array(Batch& b,std::uint64_t a,std::uint32_t n,void* o,const System& s){return request(b,a,n*8u,o,s);}
std::int32_t read_element48(Batch& b,std::uint64_t a,std::uint64_t i,void* o,const System& s){return request(b,a+i*48u,0x30,o,s);}
std::int32_t read_byte_at(Batch& b,std::uint64_t a,std::uint64_t i,void* o,const System& s){return request(b,a+i,1,o,s);}
void refresh(const Refresh& r,std::uint64_t option){if(!r.config_set(r.vmm,option,0))r.failed_notice(r.user,option);}
}
