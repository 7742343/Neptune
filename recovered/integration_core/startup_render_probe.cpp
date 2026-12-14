#include "../render_session/render_session.hpp"
#include <cstring>
#include <stdexcept>
namespace {
struct Input {bool exists;std::int32_t index;POINT position;std::uint32_t registry=0,cursor=0;};
Input* current=nullptr;
bool read(void* p,const char* name,void* out,std::uint32_t width,bool exact){
    auto& s=*static_cast<Input*>(p);++s.registry;
    if(std::strcmp(name,"login_monitor")||width!=4||!exact)throw std::runtime_error("monitor read contract");
    if(s.exists)std::memcpy(out,&s.index,4);
    return s.exists;
}
BOOL WINAPI cursor(POINT* p){++current->cursor;*p=current->position;return TRUE;}
}
extern "C" __declspec(dllexport) int startup_selection_probe(neptune::render_selection::State* state,
    const neptune::display::State* displays,neptune::display::ScaleState* scale,
    int exists,std::int32_t index,std::int32_t x,std::int32_t y,std::uint32_t* calls){
    Input input{exists!=0,index,{x,y}};current=&input;
    const auto selected=neptune::render_selection::initialize_startup_monitor(*state,*displays,*scale,{&input,read,cursor});
    calls[0]=input.registry;calls[1]=input.cursor;return selected;
}
extern "C" __declspec(dllexport) void startup_rectangle_probe(const RECT* input,float row,RECT* out){
    *out=neptune::render_session::startup_rectangle(*input,row);
}
