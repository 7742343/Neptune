#include "formatted_text.hpp"
#include "../text_format/text_format.hpp"
#include <cstring>
namespace neptune::draw {
void formatted_text(Writer& w,const Point& p,std::uint32_t a,std::uint32_t b,std::uint32_t c,float d,std::uint16_t flags,const char16_t* fmt,const std::uint64_t* args) {
    if(reinterpret_cast<std::uintptr_t>(w.cursor)+0x120>reinterpret_cast<std::uintptr_t>(w.end))return;
    w.cursor[0]=1;
    std::memcpy(w.cursor+4,&p,8);std::memcpy(w.cursor+12,&a,4);std::memcpy(w.cursor+16,&b,4);
    std::memcpy(w.cursor+20,&c,4);std::memcpy(w.cursor+24,&d,4);std::memcpy(w.cursor+2,&flags,2);
    const auto bytes=text::format(reinterpret_cast<char16_t*>(w.cursor+32),fmt,args)*2u+2u;
    std::memcpy(w.cursor+28,&bytes,4);
    *w.advance+=static_cast<std::int64_t>(static_cast<std::int32_t>(bytes))+32;
}
}
