// Test-only direct execution of the original CPU leaf routines.
#include "aim_ballistics.hpp"
#include <memory>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::ObjectState object{};Q::ObjectViewState view{};neptune::object_names::Entry metadata{};Q::MotionHistory motion{};
    Q::AimPredictionState state{};Q::AimSmoothingState smoothing{};neptune::config::Storage options{};
    Q::FinalControlState controls{};Q::FinalTargetState target{};std::int64_t now{};
    Q::AimVector point{},origin{};float input{},output{},time{};std::uint32_t want_time{};std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);F(0x2a6764,view.smoothed_height);
        F(0x2877a8,motion.velocity);F(0x2a7584,state.vertical_compensation);F(0x2c3fb0,smoothing.transition_ticks);
        F(0x2a60e0,options.values);F(0x2c3f98,controls.distance_limit);F(0x2a7594,target.distance);F(0x2876b0,now);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,metadata);F(0x40,point);F(0x50,origin);F(0x60,input);F(0x64,output);F(0x68,time);F(0x6c,want_time);
#undef F
    }
};
}
extern "C" __declspec(dllexport) unsigned aim_ballistics_schema(std::uint64_t* out){auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_ballistics_probe(unsigned mode,std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}
    const auto old=_mm_getcsr();_mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* metadata=&c.metadata;std::memcpy(base+0x2a7578,&metadata,8);
        if(mode==0)c.output=reinterpret_cast<float(*)(float)>(base+0x43558)(c.input);
        else if(mode==1)c.output=reinterpret_cast<float(*)(const float*,const float*,float*)>(base+0x478a4)(c.point.data(),c.origin.data(),c.want_time?&c.time:nullptr);
        else if(mode==2)c.output=reinterpret_cast<float(*)(float*,const float*)>(base+0x4563c)(c.point.data(),c.origin.data());
        else if(mode==3)c.output=reinterpret_cast<float(*)(float)>(base+0x4542c)(c.input);
        else c.output=reinterpret_cast<float(*)(void*)>(base+0x38d10)(nullptr);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        if(mode==0)c.output=Q::ballistic_speed(c.object,c.input);
        else if(mode==1)c.output=Q::ballistic_drop(c.object,c.point,c.origin,c.want_time?&c.time:nullptr);
        else if(mode==2){Q::AimBallisticContext context{c.object,c.view,c.metadata,c.motion,c.state};c.output=Q::predict_ballistic_target(c.point,c.origin,context);}
        else if(mode==3)c.output=Q::normalize_aim_angle(c.input);
        else c.output=Q::aim_smoothing_scale(c.smoothing,c.object,c.options,c.controls,c.target,c.now);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after;
}
