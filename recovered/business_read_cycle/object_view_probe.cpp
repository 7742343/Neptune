#include "object_view.hpp"
#include <cstring>
#include <vector>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,S=0x7f000000000;
struct Field {std::uint64_t address;std::uint32_t size;void* data;};
struct Context {
    neptune::business::FrameEntry entry{};Q::ObjectState state{};Q::ObjectViewState view{};Q::ObjectViewScratch scratch{};
    neptune::frame_results::Outputs camera{};neptune::config::Storage config{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6559,state.previous_config);F(0x2a66c0,entry.ready_snapshot);F(0x2a66c1,state.current_results);
        F(0x2876e0,camera.position);F(0x287770,view.origin);F(0x2a6764,view.smoothed_height);F(0x2a6768,view.control_value);
        F(0x2a60e0,config.values);
#undef F
        fields.push_back({S+0x71430,sizeof(scratch.transform),scratch.transform.data()});
    }
};
}
extern "C" __declspec(dllexport) unsigned object_view_schema(std::uint64_t* output){Context c;c.schema();unsigned i=0,offset=0;for(const auto& f:c.fields){output[i++]=f.address;output[i++]=f.size;output[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) void object_view_probe(std::uint8_t* packet){
    Context c;c.schema();std::size_t offset=0;for(const auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    c.state.selector_option=c.config.values[0x2a6134-0x2a60e0];
    Q::object_view(c.entry,c.state,c.view,c.scratch,c.camera,c.config);
    offset=0;for(const auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}
}
