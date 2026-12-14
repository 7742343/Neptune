// Test-only CPU/reference adapter. B718 and all internal original callees run.
#include "aim_controller.hpp"
#include <memory>
#include <bit>
#include <vector>
#include <xmmintrin.h>
namespace Q=neptune::business_read_cycle;
namespace {
constexpr std::uint64_t B=0x140000000,P=0x7e000000000;
struct Field{std::uint64_t address;std::uint32_t size;void* data;};
struct Context{
    Q::AimControllerState state{};Q::ObjectState object{};Q::ObjectViewState view{};neptune::object_names::Entry metadata{};
    Q::MotionHistory target_motion{},selected_motion{};Q::AimPredictionState prediction{};Q::FinalTargetState target{};Q::FinalControlState controls{};
    neptune::frame_reads::State frame{};neptune::frame_results::Outputs camera{};Q::ProjectionState projection{};Q::ProjectionDerived derived{};
    neptune::render_metrics::State metrics{};neptune::config::Storage options{};std::uint8_t warning{};std::uint32_t rate{},seed{};
    neptune::devices::Runtime device{};neptune::devices::Environment environment{};
    Q::AimVector point{};neptune::draw::Point movement{},offsets{};float scale{};std::uint32_t pointers{},projection_only{},driver_result{},driver_calls{},driver_argument{};
    std::vector<Field> fields;
    void schema(){
#define F(r,v) fields.push_back({B+(r),sizeof(v),&(v)})
        F(0x2a6559,object.previous_config);F(0x2a66c1,object.current_results);F(0x2a6764,view.smoothed_height);
        F(0x2877a8,target_motion.velocity);F(0x28a9e8,selected_motion.velocity);F(0x2a7584,prediction.vertical_compensation);
        F(0x2a7580,target.auxiliary);F(0x2a7581,target.vehicle_selected);F(0x2a7582,target.forced_actor);F(0x2a7588,target.position);F(0x2a7594,target.distance);F(0x20ad54,target.selected_bone);
        F(0x2a75bc,controls.smoothing);F(0x2a7583,controls.auto_fire);F(0x2a60e0,options.values);F(0x287682,warning);F(0x2e7f70,rate);F(0x5ea9e0,seed);
        F(0x2876b0,frame.time.milliseconds);F(0x28774c,frame.world.fallback_count);F(0x2876c0,camera.stamp);F(0x2876e0,camera.position);F(0x2876f0,camera.rotation);
        F(0x2876ec,projection.x_scale);F(0x287700,projection.matrix);F(0x2876a8,derived.movement);F(0x2e8e70,metrics.half_width);
        F(0x2a7598,state.last_stamp);F(0x2a75a0,state.last_world_time);F(0x2a75a8,state.last_rotation);F(0x2a75b4,state.pending);
        F(0x2a78a8,state.circle);F(0x2a78c8,state.offset);F(0x2a78f0,state.speed);
#undef F
#define F(r,v) fields.push_back({P+(r),sizeof(v),&(v)})
        F(0,metadata);F(0x40,point);F(0x50,movement);F(0x60,offsets);F(0x70,scale);F(0x74,pointers);F(0x78,projection_only);
        F(0x7c,driver_result);F(0x80,driver_calls);F(0x84,driver_argument);
#undef F
    }
};
thread_local Context* active;
std::int32_t native_driver(std::uint8_t wait){++active->driver_calls;active->driver_argument=wait;return static_cast<std::int32_t>(active->driver_result);}
std::int32_t candidate_driver(void*,std::uint8_t wait){return native_driver(wait);}
}
extern "C" __declspec(dllexport) unsigned aim_controller_schema(std::uint64_t* out){auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();unsigned i=0,offset=0;for(auto& f:c.fields){out[i++]=f.address;out[i++]=f.size;out[i++]=offset;offset+=f.size;}return static_cast<unsigned>(c.fields.size());}
extern "C" __declspec(dllexport) unsigned aim_controller_probe(std::uint8_t* packet,void* image,unsigned csr){
    auto storage=std::make_unique<Context>();auto& c=*storage;c.schema();std::size_t offset=0;for(auto& f:c.fields){std::memcpy(f.data,packet+offset,f.size);offset+=f.size;}active=&c;
    c.device.driver.check=&candidate_driver;const auto old=_mm_getcsr();_mm_setcsr(csr);
    // Existing3694 has a scalar recovered ABI; its unused original SIMD lanes
    // have no defined exception-flag equivalence (verify_rotation.py78..79).
    // Determine that exact input path with the original scalar operation order,
    // then reset status so this test classification cannot affect either run.
    float amount;std::array<float,4> quaternion;
    std::memcpy(&amount,c.object.current_results.data()+0x2a66dc-0x2a66c1,4);
    std::memcpy(quaternion.data(),c.object.current_results.data()+0x2a66fc-0x2a66c1,16);
    bool quaternion_path=false;
    if(!c.warning&&amount>std::bit_cast<float>(0x3f333333u)){
        auto sum=_mm_mul_ss(_mm_set_ss(quaternion[0]),_mm_set_ss(quaternion[0]));
        for(unsigned i=1;i<4;++i)sum=_mm_add_ss(sum,_mm_mul_ss(_mm_set_ss(quaternion[i]),_mm_set_ss(quaternion[i])));
        const auto error=_mm_cvtss_f32(_mm_sub_ss(_mm_sqrt_ss(sum),_mm_set_ss(1.f)));
        quaternion_path=std::bit_cast<float>(0x38d1b717u)>std::bit_cast<float>(std::bit_cast<std::uint32_t>(error)&0x7fffffffu);
    }
    // Existing7B20/trig ABI likewise compares output words rather than unused
    // packed-lane flags. Large angles first evaluate the discarded fast path.
    std::array<float,3> rotation;std::memcpy(rotation.data(),c.camera.rotation.data(),12);
    if(!c.warning&&amount>std::bit_cast<float>(0x3f333333u)&&!quaternion_path&&c.object.current_results[0]){
        std::memcpy(rotation.data(),c.object.current_results.data()+3,8);
    }
    bool large_angle_path=false;
    for(const auto angle:rotation){
        const auto radians=_mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(angle),_mm_set_ss(std::bit_cast<float>(0x3c8efa35u))));
        if(std::bit_cast<float>(std::bit_cast<std::uint32_t>(radians)&0x7fffffffu)>10000.f)large_angle_path=true;
    }
    _mm_setcsr(csr);
    if(image){auto* base=static_cast<std::uint8_t*>(image);for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(base+f.address-B,f.data,f.size);
        auto* metadata=&c.metadata;std::memcpy(base+0x2a7578,&metadata,8);const auto driver=&native_driver;std::memcpy(base+0x28dcb8,&driver,8);
        reinterpret_cast<void(*)(float*,neptune::draw::Point*,std::uint8_t,float,neptune::draw::Point*)>(base+0x4599c)(c.pointers&1?c.point.data():nullptr,c.pointers&2?&c.movement:nullptr,static_cast<std::uint8_t>(c.projection_only),c.scale,c.pointers&4?&c.offsets:nullptr);
        for(auto& f:c.fields)if(f.address>=B&&f.address<B+0x1000000)std::memcpy(f.data,base+f.address-B,f.size);
    }else{
        Q::AimControllerContext context{c.state,c.object,c.view,c.metadata,c.target_motion,c.selected_motion,c.prediction,c.target,c.controls,c.frame,c.camera,c.projection,c.derived,c.metrics,c.options,c.warning,c.rate,c.seed,c.device,c.environment};
        Q::update_aim_controller(context,c.pointers&1?&c.point:nullptr,c.pointers&2?&c.movement:nullptr,static_cast<std::uint8_t>(c.projection_only),c.scale,c.pointers&4?&c.offsets:nullptr);
    }
    const auto after=_mm_getcsr();_mm_setcsr(old);active=nullptr;offset=0;for(auto& f:c.fields){std::memcpy(packet+offset,f.data,f.size);offset+=f.size;}return after|(quaternion_path?0x10000u:0u)|(large_angle_path?0x20000u:0u);
}
