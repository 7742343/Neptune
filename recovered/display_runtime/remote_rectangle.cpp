#include "remote_rectangle.hpp"
#include <cstring>
namespace neptune::display {
namespace {
std::uint64_t add(std::uint64_t address,std::int32_t offset){return address+static_cast<std::uint64_t>(static_cast<std::int64_t>(offset));}
std::int32_t difference(LONG a,LONG b){const auto bits=static_cast<std::uint32_t>(a)-static_cast<std::uint32_t>(b);std::int32_t result;std::memcpy(&result,&bits,4);return result;}
}
bool read_rectangle(RECT& rectangle,const RectangleSource& source,MemReadEx read){
    std::uint64_t first,second,third;
    if(!read(source.handle,source.pid,source.root_address,reinterpret_cast<PBYTE>(&first),8,nullptr,0x101))return false;
    if(!read(source.handle,source.pid,add(first,source.first_offset),reinterpret_cast<PBYTE>(&second),8,nullptr,0x101))return false;
    if(source.optional_offset==0)return read(source.handle,source.pid,add(second,source.rectangle_offset),reinterpret_cast<PBYTE>(&rectangle),16,nullptr,0x101)!=FALSE;
    if(!read(source.handle,source.pid,add(second,source.optional_offset),reinterpret_cast<PBYTE>(&third),8,nullptr,0x101))return false;
    return read(source.handle,source.pid,add(third,source.rectangle_offset),reinterpret_cast<PBYTE>(&rectangle),16,nullptr,0x101)!=FALSE;
}
void update_scale(ScaleState& state,const RectangleSource& source,MemReadEx read,const RenderFailure& failure){
    if(!read_rectangle(state.target_rectangle,source,read))failure.fail(failure.user,6,0);
    state.x=static_cast<float>(difference(state.display_rectangle.right,state.display_rectangle.left))/static_cast<float>(difference(state.target_rectangle.right,state.target_rectangle.left));
    state.y=static_cast<float>(difference(state.display_rectangle.bottom,state.display_rectangle.top))/static_cast<float>(difference(state.target_rectangle.bottom,state.target_rectangle.top));
}
}
