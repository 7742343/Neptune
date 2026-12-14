#include "web_radar.hpp"
#include <new>
using namespace neptune::web_radar;
extern "C" __declspec(dllexport) std::size_t web_radar_size(){return sizeof(State);}
extern "C" __declspec(dllexport) std::size_t web_radar_offset(unsigned which){
    const std::size_t offsets[]={offsetof(State,control),offsetof(State,connected),offsetof(State,status),
        offsetof(State,event),offsetof(State,frames),offsetof(State,operation),offsetof(State,saved),
        offsetof(State,address),offsetof(State,port),offsetof(State,status_labels),offsetof(State,button_labels)};
    return offsets[which];
}
extern "C" __declspec(dllexport) void web_radar_construct(void* pointer){new(pointer)State;}
extern "C" __declspec(dllexport) std::int32_t web_radar_probe(unsigned mode,State* state,const Api* api,
    const volatile std::uint8_t* active,std::int32_t status){
    switch(mode){
    case 0:initialize(*state,*api);break;
    case 1:publish_status(*state,status);break;
    case 2:request_toggle(*state,*api);break;
    case 3:control_worker(*state,*api);break;
    case 4:saved_worker(*state,*api);break;
    case 5:return connect(*state,*api);
    case 6:disconnect(*state,*api);break;
    case 7:http_worker(*state,*active,*api);break;
    default:return -999;
    }
    return 0;
}
