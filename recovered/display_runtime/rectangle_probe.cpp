#include "remote_rectangle.hpp"
namespace D=neptune::display;
namespace {struct Failure {std::uint32_t code;};void fail(void*,std::uint8_t code,std::uint32_t){throw Failure{code};}}
extern "C" __declspec(dllexport) std::uint64_t rectangle_probe(unsigned mode,void* output,const D::RectangleSource* source,D::MemReadEx read){
    try{
        if(mode==0)return D::read_rectangle(*static_cast<RECT*>(output),*source,read)?1:0;
        if(mode==1){D::update_scale(*static_cast<D::ScaleState*>(output),*source,read,{nullptr,fail});return 0;}
        return ~0ULL;
    }catch(const Failure& error){return 0x8000000000000000ULL|error.code;}
}
