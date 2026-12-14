#include "object_catalog.hpp"
#include <algorithm>
#include <cstdlib>
#include <cstring>
namespace neptune::object_catalog {
namespace {
bool pointer(std::uint64_t v){return !(v&0xffff800000000007ull)&&(v&0x7fffffff0000ull);}
#include "catalog_data.inc"
Entry* available(object_names::Cache& cache,std::uint32_t key,const Memory& m){
    auto* n=cache.buckets+(key&1023);
    while(n->valid){
        if(!n->next){n->next=static_cast<Entry*>(m.allocate(m.user,sizeof(Entry)));n->next->valid=0;n->next->next=nullptr;}
        n=n->next;
    }
    return n;
}
const char16_t* text(std::uint32_t rva){
    for(const auto& t:text_identities)if(t.rva==rva)return t.text;
    return nullptr;
}
}
const Descriptor& descriptor(std::uint32_t hash){
    const auto it=std::lower_bound(std::begin(catalog),std::end(catalog),hash,[](const Descriptor& d,std::uint32_t h){return d.hash<h;});
    return it!=std::end(catalog)&&it->hash==hash?*it:default_descriptor;
}
const TextIdentity* texts(std::size_t& count){count=std::size(text_identities);return text_identities;}
void reset_directory(Pool& pool,const font::RasterMemory& memory){
    if(pool.directory)memory.release(memory.user,pool.directory);
    pool.directory=static_cast<std::uint64_t*>(memory.allocate(memory.user,0x3c0));
    std::memset(pool.directory,0,0x3c0);
}
void reset_pages(Pool& pool,const font::RasterMemory& memory){
    if(!pool.pages){
        pool.pages=static_cast<Page*>(memory.allocate(memory.user,0x4000));
        std::memset(pool.pages,0,0x4000);
    }else{
        for(unsigned i=0;i<1024;++i){
            auto& page=pool.pages[i];page.address=0;
            if(page.entries){memory.release(memory.user,page.entries);page.entries=nullptr;}
        }
    }
}
std::uint32_t name_hash(const char* bytes,std::int32_t length){
    std::uint32_t hash=0;
    for(std::int32_t i=0;i<length;++i)hash=hash*131u+static_cast<std::uint32_t>(static_cast<std::int8_t>(bytes[i]));
    return hash;
}
std::int32_t resolve(Pool& pool,std::uint32_t key,std::uint64_t& result,const Remote& remote,const Memory& m){
    if(key>2000000u)return -1;
    const auto group=key/16772u;auto base=pool.directory[group];
    if(!base){
        const auto source=pool.root+group*8ull;
        const auto start=((source^pool.root)&~0xfffull)?source&~0xfffull:pool.root;
        const auto end=std::min(pool.root+0x3c0ull,(start&~0xfffull)+0x1000ull);
        if(!remote.read(remote.handle(),remote.process(),start,reinterpret_cast<std::uint8_t*>(pool.directory)+(start-pool.root),std::uint32_t(end-start),nullptr,0x101))return -2;
        base=pool.directory[group];if(!pointer(base)){pool.directory[group]=0;return -3;}
    }
    const auto offset=key-group*16772u;const auto hash=std::uint32_t((base>>12)^(base>>21))&1023u;
    auto index=hash;std::uint64_t* entries;
    for(;;){
        auto& page=pool.pages[index];
        if(page.address==base){entries=page.entries;if(entries[offset]){result=entries[offset];return 0;}break;}
        if(!page.address){page.address=base;page.entries=static_cast<std::uint64_t*>(m.allocate(m.user,0x20c20));std::memset(page.entries,0,0x20c20);entries=page.entries;break;}
        index=(index+1u)&1023u;if(index==hash){remote.fail_fast(0x3c6);std::abort();}
    }
    const auto source=base+offset*8ull;const auto start=(source>>12)==(base>>12)?base:source&~0xfffull;
    const auto end=std::min(base+0x20c20ull,(start&~0xfffull)+0x1000ull);
    if(!remote.read(remote.handle(),remote.process(),start,reinterpret_cast<std::uint8_t*>(entries)+(start-base),std::uint32_t(end-start),nullptr,0x101))return -4;
    const auto value=entries[offset];if(!pointer(value)){entries[offset]=0;return -5;}result=value;return 0;
}
std::int32_t read_ascii(std::uint64_t address,char* out,std::uint32_t capacity,const Remote& remote){
    std::array<std::uint8_t,8> bytes;std::uint8_t count=(0xf8u-std::uint8_t(address))&8u;
    if(!remote.read(remote.handle(),remote.process(),address,bytes.data(),count,nullptr,0))return -1000;
    std::uint32_t consumed=0;
    for(;;){
        for(std::uint8_t i=0;i<count;++i){
            const auto at=consumed+i;if(at==capacity-1u){out[at]=0;return static_cast<std::int32_t>(at);}
            const auto value=bytes[i];out[at]=static_cast<char>(value);
            if(!value)return static_cast<std::int32_t>(at);
            if(std::uint8_t(value-0x20u)>0x5eu)return -999;
        }
        consumed+=count;count=8;
        if(!remote.read(remote.handle(),remote.process(),address+consumed,bytes.data(),8,nullptr,0))return -1000;
    }
}
std::int32_t read_name(Pool& pool,std::uint32_t key,char* out,const Remote& remote,const Memory& m){
    std::uint64_t address;const auto result=resolve(pool,key,address,remote,m);
    return result<0?result:read_ascii(address+0x10,out,64,remote);
}
void insert(StateView s,std::uint32_t key,const Descriptor& d,const Memory& m){
    auto* n=available(s.cache,key,m);auto* bytes=reinterpret_cast<std::uint8_t*>(n);
    std::memcpy(bytes+8,&d.color,4);std::memcpy(bytes+12,&d.value_a,4);std::memcpy(bytes+16,&d.value_b,4);
    n->key=key;n->valid=1;n->kind=d.kind;
    std::uint64_t payload=d.payload;
    if(d.kind!=0x26){
        if(!payload)payload=reinterpret_cast<std::uintptr_t>(s.default_option);
        else if(payload>=0x1402a6200ull&&payload<=0x1402a6380ull)payload=reinterpret_cast<std::uintptr_t>(s.options+payload-0x1402a6200ull);
        else payload=reinterpret_cast<std::uintptr_t>(text(static_cast<std::uint32_t>(payload-0x140000000ull)));
    }
    std::memcpy(bytes+0x20,&payload,8);n->name=s.language&&d.secondary?d.secondary:d.primary;n->reserved_06=d.tag;
}
void classify(StateView s,std::uint32_t key,const Remote& remote,const Memory& m){
    std::array<char,64> name;const auto length=read_name(s.pool,key,name.data(),remote,m);
    if(length>0)insert(s,key,descriptor(name_hash(name.data(),length)),m);
}
Entry* lookup(StateView s,std::uint32_t key,const Remote& remote,const Memory& m){
    auto* n=s.cache.buckets+(key&1023);
    for(;;){
        if(!n->valid){n->kind=0;classify(s,key,remote,m);return n;}
        if(n->key==key)return n;
        if(!n->next){n->next=static_cast<Entry*>(m.allocate(m.user,sizeof(Entry)));n->next->valid=0;n->next->next=nullptr;}
        n=n->next;
    }
}
void insert(State& s,std::uint32_t key,const Descriptor& d,const Memory& m){insert(StateView{s},key,d,m);}
void classify(State& s,std::uint32_t key,const Remote& r,const Memory& m){classify(StateView{s},key,r,m);}
Entry* lookup(State& s,std::uint32_t key,const Remote& r,const Memory& m){return lookup(StateView{s},key,r,m);}
}
