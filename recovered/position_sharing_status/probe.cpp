#include "position_sharing_status.hpp"
#include <algorithm>
#include <cstring>

namespace P=neptune::position_sharing;
namespace {
constexpr std::uintptr_t original=0x140000000ull+P::original_publication_rva;
std::uintptr_t normalized(const void* p,const P::TextPublication& text){
    const auto value=reinterpret_cast<std::uintptr_t>(p),base=reinterpret_cast<std::uintptr_t>(&text);
    return value>=base&&value<base+sizeof(text)?original+(value-base):value;
}
void relocate(P::TextPublication& text,bool to_original){
    const auto base=reinterpret_cast<std::uintptr_t>(&text);
    for(auto* table:{&text.status,&text.traffic,&text.speed})for(auto& slot:*table){
        auto value=reinterpret_cast<std::uintptr_t>(slot);
        if(to_original)value=normalized(slot,text);
        else if(value>=original&&value<original+sizeof(text))value=base+(value-original);
        slot=reinterpret_cast<const char16_t*>(value);
    }
}
struct Guarded {
    std::array<unsigned char,64> before;
    P::UiState state;
    std::array<unsigned char,64> after;
};
}
extern "C" __declspec(dllexport) int position_sharing_status_probe(
    void* source_data,void* publication_data,std::uint8_t* connected,std::uint64_t* previous){
    Guarded g;g.before.fill(0xa7);g.after.fill(0xa7);P::UiSource source;
    std::memcpy(&source,source_data,sizeof(source));
    std::memcpy(&g.state.text,publication_data,sizeof(g.state.text));
    g.state.connected=*connected;relocate(g.state.text,false);
    const auto b=P::bindings(g.state);
    if(b.connected!=&g.state.connected||b.status!=g.state.text.status.data()||
       b.traffic!=g.state.text.traffic.data()||b.speed!=g.state.text.speed.data())return 1;
    *previous=normalized(P::publish_status(source,g.state),g.state.text);
    relocate(g.state.text,true);*connected=g.state.connected;
    std::memcpy(source_data,&source,sizeof(source));
    std::memcpy(publication_data,&g.state.text,sizeof(g.state.text));
    if(!std::all_of(g.before.begin(),g.before.end(),[](auto v){return v==0xa7;})||
       !std::all_of(g.after.begin(),g.after.end(),[](auto v){return v==0xa7;}))return 2;
    return 0;
}
extern "C" __declspec(dllexport) void position_sharing_rate_probe(char16_t* output,std::int32_t value){
    P::format_byte_rate(output,value);
}
