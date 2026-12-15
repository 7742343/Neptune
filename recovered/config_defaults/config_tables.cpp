#include "config_tables.hpp"
#include "../data/recovered_config_descriptors.h"
#include <cstdlib>
#include <cstring>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace neptune::config {
[[noreturn]] void original_probe_limit(void*) {
#ifdef _MSC_VER
    __fastfail(0);
#else
    __asm__ __volatile__("int $0x29" : : "c"(0) : "memory");
    __builtin_unreachable();
#endif
}
namespace {
[[noreturn]] void exhausted(const TableEnvironment& env) {
    (env.fail_fast ? env.fail_fast : original_probe_limit)(env.context);
    std::abort();
}
int lookup(const Table& t,std::uint32_t hash,const TableEnvironment& env) {
    unsigned index=hash&255u;
    for(unsigned probe=0;probe<65536u;++probe) {
        const auto& s=t.slots[index];
        if(!s.occupied) return -1;
        if(s.hash==hash) return static_cast<int>(index);
        index=(index+1u)&255u;
    }
    exhausted(env);
}
std::uint16_t read_bound(const Table& t,std::size_t index) noexcept {
    const auto* p=t.bindings[index];
    if(t.slots[index].width==1) return p[0];
    return static_cast<std::uint16_t>(p[0]|(std::uint16_t(p[1])<<8));
}
}
void clear_occupied(Table& t) noexcept {
    for(auto& slot:t.slots) slot.occupied=0;
}
void insert(Table& t,std::uint32_t hash,std::uint8_t* binding,std::uint8_t width,
            const TableEnvironment& env) {
    unsigned index=hash&255u;
    for(unsigned probe=0;probe<65536u;++probe) {
        auto& s=t.slots[index];
        if(!s.occupied) {
            // Do not deduplicate equal hashes: the native insertion does not.
            s.occupied=1; t.bindings[index]=binding; s.hash=hash; s.width=width;
            return;
        }
        index=(index+1u)&255u;
    }
    exhausted(env);
}
void apply(const Table& t) noexcept {
    for(std::size_t i=0;i<256;++i) {
        const auto& s=t.slots[i];
        if(!s.occupied || !t.bindings[i]) continue;
        if(s.width==1) t.bindings[i][0]=static_cast<std::uint8_t>(s.value);
        else if(s.width==2) {
            t.bindings[i][0]=static_cast<std::uint8_t>(s.value);
            t.bindings[i][1]=static_cast<std::uint8_t>(s.value>>8);
        }
    }
}
void capture_values(Table& t) noexcept {
    for(std::size_t i=0;i<256;++i) {
        auto& s=t.slots[i];
        // A table loaded for export may contain stored slots with no live binding.
        if(!s.occupied || !t.bindings[i]) continue;
        if(s.width==1) s.value=static_cast<std::uint16_t>((s.value&0xff00u)|read_bound(t,i));
        else if(s.width==2) s.value=read_bound(t,i);
    }
}
bool capture_changed(Table& t) noexcept {
    bool changed=false;
    for(std::size_t i=0;i<256;++i) {
        auto& s=t.slots[i];
        if(!s.occupied || !t.bindings[i]) continue;
        if(s.width==1) {
            const auto value=read_bound(t,i);
            if((s.value&255u)!=value) {
                s.value=static_cast<std::uint16_t>((s.value&0xff00u)|value);
                changed=true;
            }
        } else if(s.width==2) {
            const auto value=read_bound(t,i);
            if(s.value!=value) {s.value=value;changed=true;}
        }
    }
    return changed;
}
void flush_changed(Table& t,const char* name,const TableEnvironment& env) {
    const auto previous = t.slots;
    if (capture_changed(t) && !env.write_registry(env.context,name,t.slots.data(),0x800)) {
        t.slots = previous; // Keep the change pending for the next save attempt.
    }
}
void merge_slots(Table& t,const std::array<Slot,256>& incoming,const TableEnvironment& env) {
    for(const auto& s:incoming) {
        if(!s.occupied) continue;
        const int index=lookup(t,s.hash,env);
        if(index>=0 && t.slots[index].width==s.width) t.slots[index].value=s.value;
    }
}
void import_file(Table& t,const char* name,const TableEnvironment& env) {
    auto* buffer=env.allocate(env.context,0x800);
    // Original allocator terminates on failure; it does not return null.
    if(env.read_file(env.context,name,buffer,0x800,true)) {
        std::array<Slot,256> incoming;
        std::memcpy(incoming.data(),buffer,0x800);
        merge_slots(t,incoming,env);
        env.write_registry(env.context,name,t.slots.data(),0x800);
    }
    env.release(env.context,buffer);
}
void load_registry(Table& t,const char* name,const TableEnvironment& env) {
    auto* buffer=env.allocate(env.context,0x800);
    if(env.read_registry(env.context,name,buffer,0x800,true)) {
        std::array<Slot,256> incoming;
        std::memcpy(incoming.data(),buffer,0x800);
        merge_slots(t,incoming,env);
    }
    env.release(env.context,buffer);
}
void register_tables(Tables& tables,Storage& values,const TableEnvironment& env) {
    Table* groups[]={&tables.esp,&tables.ar[0],&tables.items[0],&tables.advanced};
    for(unsigned group=0;group<4;++group) {
        auto& t=*groups[group];
        clear_occupied(t);
        const auto begin=neptune_recovered_config_group_first[group];
        const auto count=neptune_recovered_config_group_count[group];
        for(unsigned i=begin;i<unsigned(begin+count);++i) {
            const auto& d=neptune_recovered_config_descriptors[i];
            insert(t,d.hash,values.at(d.value_rva),d.width_bytes,env);
        }
        if(group==1) {
            std::memcpy(&tables.ar[1],&t,sizeof(Table));
            std::memcpy(&tables.ar[2],&t,sizeof(Table));
        } else if(group==2) {
            for(unsigned i=1;i<4;++i) std::memcpy(&tables.items[i],&t,sizeof(Table));
        }
    }
}
void initialize_selection(PresetSelection& ar,PresetSelection& items,
                          std::array<std::uint16_t,3>& ar_keys,
                          std::array<std::uint16_t,4>& item_keys,
                          std::uint16_t& ar_key_count,std::uint16_t& item_key_count) noexcept {
    ar.capacity=3; ar.selected=0; ar.cycle_key=0x21; ar_key_count=3; ar_keys.fill(0);
    items.capacity=4; items.selected=0; items.cycle_key=0x22; item_key_count=4; item_keys.fill(0);
    // Native 4D68 does not initialize previous or previous_cycle_key here.
}
} // namespace neptune::config
