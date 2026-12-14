#include "local_validation.hpp"
namespace V=neptune::local_validation;
extern "C" __declspec(dllexport) std::uint8_t validation_probe(unsigned mode,const char16_t* text,char16_t* out1,std::size_t cap1,char16_t* out2,std::size_t cap2){
    switch(mode){
    case 0:return V::ipv4(text);case 1:return V::port(text);case 2:return V::hostname(text);
    case 3:return V::endpoint(text);case 4:return V::parse_endpoint(text,out1,cap1,out2,cap2);
    case 5:return V::resolution(text);case 6:return V::parse_resolution(text,reinterpret_cast<std::uint16_t*>(out1),reinterpret_cast<std::uint16_t*>(out2));
    case 7:return V::uuid(text);default:return 0;
    }
}
