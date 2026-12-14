#include "text_format_ansi.hpp"
#include <cstring>

extern "C" {
__declspec(dllexport) std::uint32_t ansi_format(char* out,const char* fmt,const std::uint64_t* args) {
    return neptune::text_ansi::format(out,fmt,args);
}
__declspec(dllexport) std::uint32_t ansi_decimal(const char** p) {
    return neptune::text_ansi::decimal(*p);
}
__declspec(dllexport) std::size_t ansi_reverse(char* out,std::size_t at,const char* bytes,std::size_t n,std::uint32_t width,std::uint32_t flags) {
    return neptune::text_ansi::reverse(out,at,bytes,n,width,flags);
}
__declspec(dllexport) std::size_t ansi_u32(char* out,std::size_t at,std::uint32_t value,bool negative,std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    return neptune::text_ansi::unsigned32(out,at,value,negative,base,precision,width,flags);
}
__declspec(dllexport) std::size_t ansi_u64(char* out,std::size_t at,std::uint64_t value,bool negative,std::uint32_t base,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    return neptune::text_ansi::unsigned64(out,at,value,negative,base,precision,width,flags);
}
__declspec(dllexport) std::size_t ansi_float(char* out,std::size_t at,double value,std::uint32_t precision,std::uint32_t width,std::uint32_t flags) {
    return neptune::text_ansi::floating(out,at,value,precision,width,flags);
}
}
